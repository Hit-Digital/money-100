param([Parameter(Mandatory)][string]$PackageFolder,[switch]$TestClient)
$ErrorActionPreference = 'Stop'
$package = (Resolve-Path -LiteralPath $PackageFolder).Path
$installer = Join-Path $package 'Instalar-Money-100.exe'
$testRoot = Join-Path ([IO.Path]::GetTempPath()) ('Money-setup-qa-' + [Guid]::NewGuid().ToString('N'))
$installation = Join-Path $testRoot 'Instalação teste'
$bin = Join-Path $installation 'Programa'
$exe = Join-Path $bin 'Money 100.exe'
$dll = Join-Path $bin 'MoneyParcelas.dll'

function Run-Setup([string]$arguments,[int]$expected) {
    $process = Start-Process -FilePath $installer -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
    if ($process.ExitCode -ne $expected) { throw "Installer exit $($process.ExitCode), expected $expected" }
}
function Assert-Same([string]$file,[string]$reference) {
    if ((Get-FileHash -LiteralPath $file).Hash -ne (Get-FileHash -LiteralPath $reference).Hash) {throw "Mismatch in $file"}
}
$shell = New-Object -ComObject WScript.Shell
$desktopLink = Join-Path $installation 'Desktop\Money 100.lnk'
$menuLink = Join-Path $installation 'Menu\Money 100\Money 100.lnk'
function Assert-MoneyShortcuts {
    foreach ($path in @($desktopLink, $menuLink)) {
        if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing shortcut: $path" }
        $link = $shell.CreateShortcut($path)
        if ($link.TargetPath -ne $exe -or $link.IconLocation -ne "$exe,-104") {
            throw "Wrong shortcut target or icon: $path ($($link.IconLocation))"
        }
    }
}
$arguments = '/quiet /testdir "' + $installation + '"'
try {
    Run-Setup $arguments 0
    Assert-Same $exe (Join-Path $package 'Money 100.exe')
    Assert-Same $dll (Join-Path $package 'MoneyParcelas.dll')
    Assert-MoneyShortcuts
    $legacyLink = $shell.CreateShortcut($desktopLink)
    $legacyLink.IconLocation = "$env:WINDIR\System32\shell32.dll,0"
    $legacyLink.Save()
    $journal = Join-Path $installation 'Dados\lote-teste.ini'
    [IO.File]::WriteAllText($journal,'preserve existing journal')
    $journalHash = (Get-FileHash -LiteralPath $journal).Hash
    [IO.File]::WriteAllText($exe,'old exe')
    [IO.File]::WriteAllText($dll,'old dll')

    # Failure after the old launcher is taken offline must restore the pair.
    $busy = [IO.File]::Open($dll,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
    try { Run-Setup $arguments 1 } finally { $busy.Dispose() }
    if ([IO.File]::ReadAllText($exe) -ne 'old exe' -or [IO.File]::ReadAllText($dll) -ne 'old dll') {throw 'Failed upgrade changed the old pair'}
    Run-Setup $arguments 0
    Assert-Same $exe (Join-Path $package 'Money 100.exe')
    Assert-Same $dll (Join-Path $package 'MoneyParcelas.dll')
    if ([IO.File]::ReadAllText($exe+'.anterior') -ne 'old exe' -or [IO.File]::ReadAllText($dll+'.anterior') -ne 'old dll') {throw 'Previous version not retained'}

    # Recreate the on-disk state of a stopped setup between the two renames.
    [IO.File]::Move($exe,(Join-Path $testRoot 'interrupted.exe'))
    Run-Setup $arguments 0
    Assert-Same $exe (Join-Path $package 'Money 100.exe')
    Assert-Same $dll (Join-Path $package 'MoneyParcelas.dll')
    $lock = [Threading.Mutex]::new($false,'Local\MoneyParcelasSetupTest')
    try { Run-Setup $arguments 1 } finally { $lock.Dispose() }
    Run-Setup ('/uninstall ' + $arguments) 1
    Run-Setup '/quiet /testdir' 1
    if ((Get-FileHash -LiteralPath $journal).Hash -ne $journalHash) {throw 'Journal changed'}
    Assert-MoneyShortcuts
    if ($TestClient) {
        $clientArgs = @()
        if ($env:MONEY99_TEST_EXE) {
            $clientArgs += (Resolve-Path -LiteralPath $env:MONEY99_TEST_EXE).Path
        }
        if ($env:MONEY99_TEST_EXE_MEDIA) {
            $clientArgs += (Resolve-Path -LiteralPath $env:MONEY99_TEST_EXE_MEDIA).Path
        }
        if ($env:MONEY99_TEST_EXE_CLIENT) {
            $clientArgs += (Resolve-Path -LiteralPath $env:MONEY99_TEST_EXE_CLIENT).Path
        }
        $clientArgs += Join-Path $testRoot 'client'
        & (Join-Path $package 'test_client.exe') @clientArgs
        if ($LASTEXITCODE -ne 0) {throw "Launcher tests exited with $LASTEXITCODE"}
    }
    'OK: install, locked upgrade rollback, retry, interrupted install repair, contention, argument rejection, preserved journal.'
} finally {
    # Only this freshly allocated fixture is removable.
    if (Test-Path -LiteralPath $testRoot) {
        $resolved = (Resolve-Path -LiteralPath $testRoot).Path
        if ((Split-Path -Parent $resolved) -eq [IO.Path]::GetTempPath().TrimEnd('\') -and
            (Split-Path -Leaf $resolved) -match '^Money-setup-qa-[0-9a-f]{32}$') {
            Remove-Item -LiteralPath $resolved -Recurse -Force
        }
    }
}
