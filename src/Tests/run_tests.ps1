# Runs every DuiLib regression scenario in its own process and prints a summary.
#   .\src\Tests\run_tests.ps1                  # all scenarios, bin\DuiLibTests_asan.exe
#   .\src\Tests\run_tests.ps1 -Only 'str_|tree_'
#   .\src\Tests\run_tests.ps1 -Exe bin\DuiLibTests_mtd.exe
# Per-scenario stdout / stderr go to bin\DuiLibTests_logs\<name>.txt / <name>.err.txt.
# Exit code = number of scenarios that did not pass.
param(
    [string]$Exe = '',
    [string]$Only = '',
    [int]$TimeoutSec = 60
)

$root = Resolve-Path (Join-Path $PSScriptRoot '..\..')
if (-not $Exe) { $Exe = Join-Path $root 'bin\DuiLibTests_asan.exe' }
$Exe = (Resolve-Path $Exe).Path
$logDir = Join-Path (Split-Path $Exe) 'DuiLibTests_logs'
New-Item -ItemType Directory -Force $logDir | Out-Null

# llvm-symbolizer (for readable ASan stacks) lives next to the clang-cl used by the ASan build
$cache = Join-Path $root 'build_clang_ninja_asan\CMakeCache.txt'
if (Test-Path $cache) {
    $m = Select-String -Path $cache -Pattern '^CMAKE_CXX_COMPILER:\w+=(.+)$' | Select-Object -First 1
    if ($m) {
        $binDir = Split-Path ($m.Matches[0].Groups[1].Value -replace '/', '\')
        if (Test-Path $binDir) { $env:PATH = "$binDir;$env:PATH" }
    }
}
$env:ASAN_OPTIONS = 'abort_on_error=0:exitcode=99:symbolize=1'

$names = & $Exe
if ($Only) { $names = $names | Where-Object { $_ -match $Only } }

$failed = 0
foreach ($n in $names) {
    $out = Join-Path $logDir "$n.txt"
    $err = Join-Path $logDir "$n.err.txt"
    $p = Start-Process $Exe -ArgumentList $n -PassThru -NoNewWindow -RedirectStandardOutput $out -RedirectStandardError $err
    $null = $p.Handle
    if (-not $p.WaitForExit($TimeoutSec * 1000)) {
        $p.Kill()
        $r = 'TIMEOUT'
    }
    else {
        $r = switch ($p.ExitCode) { 0 { 'pass' } 1 { 'CHECK' } 2 { 'SETUP' } 3 { 'HANG' } default { "CRASH($($p.ExitCode))" } }
        $a = Select-String -Path $err -Pattern 'ERROR: AddressSanitizer: (\S+)' | Select-Object -First 1
        if ($a) { $r = 'ASAN ' + $a.Matches[0].Groups[1].Value }
    }
    if ($r -ne 'pass') {
        $failed++
        $detail = Select-String -Path $out -Pattern 'FAILED|HANG' | Select-Object -First 1
        if ($detail) { $r += '  ' + $detail.Line.Trim() }
    }
    '{0,-24} {1}' -f $n, $r
}
''
'{0} scenario(s), {1} failed. Logs: {2}' -f @($names).Count, $failed, $logDir
exit $failed
