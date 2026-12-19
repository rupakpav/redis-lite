"""Run the acceptance scenarios against the built server and client."""

from contextlib import contextmanager
import socket
import struct
import subprocess
import sys


ADDRESS = ("127.0.0.1", 6379)


@contextmanager
def running_server(executable):
    with subprocess.Popen([executable], stdout=subprocess.PIPE) as process:
        try:
            if process.stdout.readline().strip() != b"Listening on 127.0.0.1:6379":
                raise RuntimeError("Server failed to start. Check that TCP port 6379 is free.")
            yield
        finally:
            process.terminate()
            process.wait(timeout=5)


@contextmanager
def session():
    with socket.create_connection(ADDRESS, timeout=5) as sock, sock.makefile("rb") as replies:
        yield sock, replies


def exchange(sock, replies, pairs):
    sock.sendall(b"".join(request + b"\n" for request, _ in pairs))
    for request, expected in pairs:
        actual = replies.readline()
        if actual != expected + b"\n":
            raise AssertionError(f"{request[:80]!r}: expected {expected!r}, got {actual!r}")


def size_and_transactions():
    with session() as (sock, replies):
        exchange(sock, replies, [
            (b"SIZE", b"SIZE 0"), (b"SIZE extra", b"ERROR INVALID_ARGUMENTS"),
            (b"SET a 1", b"OK"), (b"SET a 2", b"OK"), (b"SIZE", b"SIZE 1"),
            (b"BEGIN", b"OK"), (b"SET b 3", b"OK"), (b"SIZE", b"SIZE 2"),
            (b"DEL a", b"DELETED 1"), (b"SIZE", b"SIZE 1"),
            (b"ROLLBACK", b"OK"), (b"SIZE", b"SIZE 1"), (b"EXISTS a", b"EXISTS 1"),
            (b"BEGIN", b"OK"), (b"SET b 3", b"OK"), (b"COMMIT", b"OK"),
            (b"SIZE", b"SIZE 2"), (b"DEL a", b"DELETED 1"),
            (b"DEL b", b"DELETED 1"), (b"SIZE", b"SIZE 0"),
        ])


def protocol_and_transactions():
    with session() as (sock, replies):
        exchange(sock, replies, [
            (b"EXISTS score", b"EXISTS 0"), (b"EXISTS", b"ERROR INVALID_ARGUMENTS"),
            (b"GET score", b"NOT_FOUND"), (b"DEL score", b"DELETED 0"),
            (b"  SET  score   10  \r", b"OK"), (b"GET Score", b"NOT_FOUND"),
            (b"SET Score 20", b"OK"), (b"EXISTS Score", b"EXISTS 1"),
            (b"EXISTS SCORE", b"EXISTS 0"),
            (b"GET score", b"VALUE 10"), (b"GET Score", b"VALUE 20"),
            (b"COMMIT", b"ERROR NO_TRANSACTION"), (b"BEGIN", b"OK"),
            (b"BEGIN", b"ERROR TRANSACTION_ACTIVE"), (b"DEL score", b"DELETED 1"),
            (b"GET score", b"NOT_FOUND"), (b"EXISTS score", b"EXISTS 0"),
            (b"SET score 20", b"OK"),
            (b"SET score 20 extra", b"ERROR INVALID_ARGUMENTS"),
            (b"SET score", b"ERROR INVALID_ARGUMENTS"), (b"", b"ERROR INVALID_ARGUMENTS"),
            (b"   ", b"ERROR INVALID_ARGUMENTS"), (b"get score", b"ERROR UNKNOWN_COMMAND"),
            (b"ROLLBACK extra", b"ERROR INVALID_ARGUMENTS"), (b"GET a\tb", b"ERROR INVALID_ARGUMENTS"),
            (b"SET score x\x7f", b"ERROR INVALID_ARGUMENTS"),
            (b"SET score x\x00", b"ERROR INVALID_ARGUMENTS"),
            (b"SET score \xff", b"ERROR INVALID_ARGUMENTS"),
            (b"GET score", b"VALUE 20"), (b"COMMIT", b"OK"),
            (b"BEGIN", b"OK"), (b"SET score 99", b"OK"),
        ])
        sock.sendall(b"COMMIT")  # EOF must discard this unfinished line and the transaction.

    with session() as (sock, replies):
        exchange(sock, replies, [(b"GET score", b"VALUE 20"), (b"BEGIN", b"OK"),
                                 (b"DEL score", b"DELETED 1")])
        linger_format = "HH" if sys.platform == "win32" else "ii"
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack(linger_format, 1, 0))
    with session() as (sock, replies):
        exchange(sock, replies, [(b"GET score", b"VALUE 20"), (b"COMMIT", b"ERROR NO_TRANSACTION")])


def framing_and_limits():
    key = ("я" * 32).encode()
    value = ("😀" * 256).encode()
    with session() as (sock, replies):
        sock.sendall(b"SE")
        sock.sendall(b"T " + key[:1])
        sock.sendall(key[1:] + b" " + value + b"\r")
        sock.sendall(b"\n")
        assert replies.readline() == b"OK\n"
        exchange(sock, replies, [
            (b"GET " + key, b"VALUE " + value),
            (b"SET " + key + b"x v", b"ERROR LIMIT_EXCEEDED"),
            (b"SET " + key + b" " + value + b"x", b"ERROR LIMIT_EXCEEDED"),
            (b"GET " + key, b"VALUE " + value),
            (b"GET score".ljust(1100), b"VALUE 20"),
            (b"GET score".ljust(1100) + b"\r", b"VALUE 20"),
            (b"BEGIN", b"OK"), (b"DEL score", b"DELETED 1"),
        ])
        sock.sendall(b"SET " + b"z" * 1097)  # 1101 bytes even before LF.
        assert replies.readline() == b"ERROR LINE_TOO_LONG\n"
        assert replies.read(1) == b""
    with session() as (sock, replies):
        exchange(sock, replies, [(b"GET score", b"VALUE 20")])


def sequential_clients():
    with session() as (first, replies), session() as (second, waiting):
        exchange(first, replies, [(b"BEGIN", b"OK"), (b"SET queued yes", b"OK")])
        second.sendall(b"GET queued\n")
        second.settimeout(0.15)
        try:
            second.recv(1)
        except socket.timeout:
            pass
        else:
            raise AssertionError("Second client received a response during the first session")
        second.settimeout(5)
        exchange(first, replies, [(b"COMMIT", b"OK")])
        first.shutdown(socket.SHUT_WR)
        assert waiting.readline() == b"VALUE yes\n"


def capacity_and_series():
    with session() as (sock, replies):
        exchange(sock, replies, [(b"GET score", b"NOT_FOUND")])
        exchange(sock, replies, [(f"SET k{i} x".encode(), b"OK") for i in range(1000)])
        exchange(sock, replies, [
            (b"SIZE", b"SIZE 1000"), (b"SET extra x", b"ERROR LIMIT_EXCEEDED"), (b"SET k999 y", b"OK"),
            (b"BEGIN", b"OK"), (b"SET extra y", b"ERROR LIMIT_EXCEEDED"),
            (b"SET k0 copy", b"OK"), (b"DEL k999", b"DELETED 1"), (b"SET extra y", b"OK"),
            (b"COMMIT", b"OK"), (b"GET k999", b"NOT_FOUND"), (b"GET extra", b"VALUE y"),
            (b"GET k0", b"VALUE copy"),
        ])


def console_client(executable):
    key = "цвет".encode()
    value = "синий".encode()
    commands = [
        b"SET " + key + b" " + value, b"GET " + key, b"SET score 10", b"BEGIN",
        b"SET score 20", b"GET score", b"COMMIT", b"BEGIN", b"DEL score", b"GET score",
    ]
    result = subprocess.run([executable], input=b"\n".join(commands) + b"\n",
                            stdout=subprocess.PIPE, check=True, timeout=5)
    assert result.stdout.splitlines() == [
        b"OK", b"VALUE " + value, b"OK", b"OK", b"OK", b"VALUE 20",
        b"OK", b"OK", b"DELETED 1", b"NOT_FOUND",
    ]
    with session() as (sock, replies):
        exchange(sock, replies, [(b"GET score", b"VALUE 20"), (b"GET " + key, b"VALUE " + value)])


if __name__ == "__main__":
    server, client = sys.argv[1:]
    with running_server(server):
        size_and_transactions()
        protocol_and_transactions()
        framing_and_limits()
        sequential_clients()
        console_client(client)
    with running_server(server):
        capacity_and_series()
    print("All TCP and console client scenarios passed.")
