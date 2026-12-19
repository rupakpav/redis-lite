#include "protocol.hpp"
#include "store.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

#define CHECK(condition) do { \
    if (!(condition)) { \
        throw std::runtime_error(std::string(__FILE__) + ":" + std::to_string(__LINE__) + ": " #condition); \
    } \
} while (false)

void testStore() {
    Store store;
    CHECK(store.size() == 0);
    CHECK(store.get("key") == nullptr);
    CHECK(!store.del("key"));
    CHECK(store.set("key", "first"));
    CHECK(store.set("key", "second"));
    CHECK(store.size() == 1);
    CHECK(store.get("key") && *store.get("key") == "second");
    CHECK(store.get("Key") == nullptr);
    CHECK(store.del("key"));
    CHECK(store.size() == 0);

    for (int i = 0; i < 1000; ++i) {
        CHECK(store.set("k" + std::to_string(i), "value"));
    }
    CHECK(!store.set("extra", "value"));
    CHECK(store.set("k0", "updated"));
    CHECK(store.size() == 1000);
    CHECK(store.del("k1"));
    CHECK(store.set("extra", "value"));
    CHECK(store.size() == 1000);
}

void testTransactions() {
    Store store;
    Transaction transaction;
    CHECK(store.set("a", "original"));
    CHECK(!transaction.commit(store));
    CHECK(!transaction.rollback());
    CHECK(transaction.begin(store));
    CHECK(!transaction.begin(store));
    CHECK(transaction.view(store).set("b", "new"));
    CHECK(transaction.view(store).del("a"));
    CHECK(transaction.view(store).size() == 1);
    CHECK(store.get("a") && *store.get("a") == "original");
    CHECK(store.get("b") == nullptr);
    CHECK(transaction.rollback());
    CHECK(transaction.view(store).get("a") != nullptr);
    CHECK(store.get("b") == nullptr);
    CHECK(transaction.begin(store));
    CHECK(transaction.view(store).set("b", "committed"));
    CHECK(transaction.commit(store));
    CHECK(store.size() == 2);
    CHECK(store.get("b") && *store.get("b") == "committed");
    CHECK(!transaction.commit(store));
    CHECK(transaction.begin(store));
    CHECK(transaction.view(store).del("a"));
    transaction.discard();
    CHECK(store.get("a") != nullptr);
}

void testProtocol() {
    Protocol protocol;
    const auto set = protocol.parse("  SET  key   value  ");
    CHECK(set.operation == Operation::Set);
    CHECK(set.key == "key");
    CHECK(set.value == "value");
    CHECK(protocol.parse("GET key").operation == Operation::Get);
    CHECK(protocol.parse("DEL key").operation == Operation::Del);
    CHECK(protocol.parse("EXISTS key").operation == Operation::Exists);
    CHECK(protocol.parse("SIZE").operation == Operation::Size);
    CHECK(protocol.parse("BEGIN").operation == Operation::Begin);
    CHECK(protocol.parse("COMMIT").operation == Operation::Commit);
    CHECK(protocol.parse("ROLLBACK").operation == Operation::Rollback);
    CHECK(protocol.parse("SIZE extra").error == "ERROR INVALID_ARGUMENTS");
    CHECK(protocol.parse("SET key").error == "ERROR INVALID_ARGUMENTS");
    CHECK(protocol.parse("GET key extra").error == "ERROR INVALID_ARGUMENTS");
    CHECK(protocol.parse("").error == "ERROR INVALID_ARGUMENTS");
    CHECK(protocol.parse("GET a\tb").error == "ERROR INVALID_ARGUMENTS");
    CHECK(protocol.parse(std::string("GET ") + char(0xff)).error == "ERROR INVALID_ARGUMENTS");
    CHECK(protocol.parse(u8"SET ключ 値😀").operation == Operation::Set);
    for (const char* invalid : {"\xc0\x80", "\xe0\x80\x80", "\xed\xa0\x80", "\xf0\x80\x80\x80",
                                "\xf4\x90\x80\x80", "\xe2\x82", "\xc2x"}) {
        CHECK(protocol.parse(std::string("GET ") + invalid).error == "ERROR INVALID_ARGUMENTS");
    }
    CHECK(protocol.parse("get key").error == "ERROR UNKNOWN_COMMAND");
    CHECK(protocol.parse("GET " + std::string(64, 'k')).operation == Operation::Get);
    CHECK(protocol.parse("GET " + std::string(65, 'k')).error == "ERROR LIMIT_EXCEEDED");
    CHECK(protocol.parse("SET k " + std::string(1024, 'v')).operation == Operation::Set);
    CHECK(protocol.parse("SET k " + std::string(1025, 'v')).error == "ERROR LIMIT_EXCEEDED");
    const std::string value = "hello";
    CHECK(protocol.formatValue(&value) == "VALUE hello");
    CHECK(protocol.formatValue(nullptr) == "NOT_FOUND");
}

int main() {
    try {
        testStore();
        testTransactions();
        testProtocol();
        std::cout << "All C++ unit tests passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
