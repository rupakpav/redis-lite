param(
    [string] $MinGWBin = 'C:\msys64\ucrt64\bin'
)

$ErrorActionPreference = 'Stop'
$files = @(
    Join-Path $PSScriptRoot 'build-local\server.exe'
    Join-Path $PSScriptRoot 'build-local\client.exe'
    Join-Path $MinGWBin 'libstdc++-6.dll'
    Join-Path $MinGWBin 'libgcc_s_seh-1.dll'
    Join-Path $MinGWBin 'libwinpthread-1.dll'
    Join-Path $PSScriptRoot 'docs\README.txt'
)

foreach ($file in $files) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
        throw "Missing package file: $file"
    }
}

$archive = Join-Path $PSScriptRoot 'Redis-Lite-Windows-x64.zip'
$temporary = Join-Path $PSScriptRoot ([guid]::NewGuid().ToString() + '.zip')
try {
    Compress-Archive -LiteralPath $files -DestinationPath $temporary -CompressionLevel Optimal
    if ([IO.File]::Exists($archive)) {
        [IO.File]::Replace($temporary, $archive, [System.Management.Automation.Language.NullString]::Value)
    } else {
        [IO.File]::Move($temporary, $archive)
    }
    Write-Output $archive
} finally {
    [IO.File]::Delete($temporary)
}
