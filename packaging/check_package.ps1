# Checks the zip for players the way a player gets it: unpacked into a new folder, with nothing of
# the build on the path. Needs a graphics card. Takes about half a minute.
#   powershell -ExecutionPolicy Bypass -File packaging\check_package.ps1 [-Zip <file>] [-Keep]
# The user's own save and settings are not touched. -Keep leaves the folder, with its pictures.
param([string]$Zip, [switch]$Keep)
$ErrorActionPreference = 'Stop'

if (-not $Zip) {
    $packages = Join-Path $PSScriptRoot '..\build\windows-release\package\NIGHTSHIFT-*.zip'
    $Zip = (Get-ChildItem $packages | Sort-Object LastWriteTime | Select-Object -Last 1).FullName
}
Write-Output "Checking $Zip"
$script:failed = 0
function Test-That([string]$What, [bool]$Holds) {
    if ($Holds) { Write-Output "  ok    $What" }
    else { $script:failed++; Write-Output "  FAIL  $What" }
}

# A space, and letters that are in no Western code page.
$name = 'nightshift check ' + [char]0x0DBB + [char]0x0DCF + [char]0x0DAD + [char]0x0DCA
$work = Join-Path ([IO.Path]::GetTempPath()) ($name + ' ' + [guid]::NewGuid().ToString('N').Substring(0, 8))
$savedPath = $env:PATH
$savedLocal = $env:LOCALAPPDATA
try {
    $sum = "$Zip.sha256"
    if (Test-Path -LiteralPath $sum) {
        $expected = ((Get-Content -LiteralPath $sum) -split '\s+')[0]
        Test-That 'the checksum fits' ((Get-FileHash -LiteralPath $Zip -Algorithm SHA256).Hash -eq $expected)
    }

    # A copy for each run, so that they can go side by side with a log each.
    function New-Copy([string]$For) {
        $to = Join-Path $work $For
        Expand-Archive -LiteralPath $Zip -DestinationPath $to
        $top = @(Get-ChildItem -LiteralPath $to)
        if ($top.Count -ne 1 -or -not $top[0].PSIsContainer) { throw 'The zip must hold one folder' }
        $top[0].FullName
    }
    function Start-Game([string]$Folder, [string]$Arguments, [string]$From = $env:SystemRoot) {
        $process = Start-Process -FilePath (Join-Path $Folder 'nightshift.exe') -PassThru `
            -ArgumentList ($Arguments + ' --no-audio --no-vsync') -WorkingDirectory $From
        $null = $process.Handle # or the exit code is lost
        $process
    }
    function Wait-Game($Process) {
        if (-not $Process.WaitForExit(60000)) { $Process.Kill(); return 'still running after 60 s' }
        $Process.ExitCode
    }

    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $env:LOCALAPPDATA = Join-Path $work 'local'

    $first = New-Copy 'main'
    foreach ($file in 'README.txt', 'LICENSE.txt', 'THIRD_PARTY_LICENCES.txt', 'glfw3.dll', 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll') {
        Test-That "holds $file" (Test-Path -LiteralPath (Join-Path $first $file))
    }
    $extra = @(Get-ChildItem -LiteralPath $first -Recurse -File |
            Where-Object { $_.Name -eq 'greybox.json' -or $_.Extension -in '.pdb', '.lib', '.log' })
    Test-That 'holds nothing that is only for developers' ($extra.Count -eq 0)
    $program = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $first 'nightshift.exe')))
    Test-That 'the program does not hold the name of who built it' ($program.IndexOf("\Users\$env:USERNAME", [StringComparison]::OrdinalIgnoreCase) -lt 0)

    Add-Type -Namespace Check -Name Icons -MemberDefinition '[DllImport("shell32.dll", CharSet = CharSet.Unicode)] public static extern uint ExtractIconEx(string file, int index, IntPtr large, IntPtr small, uint count);'
    Test-That 'the program has its icon' ([Check.Icons]::ExtractIconEx((Join-Path $first 'nightshift.exe'), -1, [IntPtr]::Zero, [IntPtr]::Zero, 0) -eq 1)

    # Every mission and the main menu, three at a time.
    $runs = @(@{ Name = 'main'; Folder = $first; Arguments = '--screen main' })
    foreach ($mission in 1..6) {
        $runs += @{ Name = "mission $mission"; Folder = (New-Copy "mission$mission"); Arguments = "--screen play --mission $mission --difficulty hard" }
    }
    for ($i = 0; $i -lt $runs.Count; $i += 3) {
        $batch = @($runs[$i..([Math]::Min($i + 2, $runs.Count - 1))])
        foreach ($run in $batch) {
            $run.Picture = Join-Path $run.Folder 'check.png'
            $run.Process = Start-Game $run.Folder "$($run.Arguments) --frames 200 --screenshot `"$($run.Picture)`""
        }
        if ($i -eq 0) {
            # The runtime has to be the one in the package, not one this computer happens to have.
            $loaded = @()
            for ($try = 0; $try -lt 50 -and $loaded.Count -lt 3; $try++) {
                Start-Sleep -Milliseconds 50
                try { $loaded = @((Get-Process -Id $batch[0].Process.Id).Modules | Where-Object { $_.ModuleName -match '^(vcruntime140|vcruntime140_1|msvcp140)\.dll$' }) } catch { $loaded = @() }
            }
            $own = @($loaded | Where-Object { $_.FileName.StartsWith($first, 'OrdinalIgnoreCase') })
            Test-That 'uses the Visual C++ runtime of the package' ($loaded.Count -ge 3 -and $own.Count -eq $loaded.Count)
        }
        foreach ($run in $batch) {
            $exit = Wait-Game $run.Process
            $log = Join-Path $run.Folder 'logs\nightshift.log'
            $text = if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log -Encoding UTF8 } else { @() }
            $bad = @($text | Where-Object { $_ -match '\[(warn|error)\]' })
            $bad | ForEach-Object { Write-Output "        $_" }
            Test-That "$($run.Name): runs, exit code $exit" ($exit -eq 0)
            Test-That "$($run.Name): a log with no warnings" ($text.Count -gt 0 -and $bad.Count -eq 0)
            Test-That "$($run.Name): a picture" ((Test-Path -LiteralPath $run.Picture) -and (Get-Item -LiteralPath $run.Picture).Length -gt 10000)
        }
    }

    # A folder that may not be written to: a file is in the way of logs\.
    $locked = New-Copy 'locked'
    Set-Content -LiteralPath (Join-Path $locked 'logs') -Value 'in the way'
    $crash = New-Copy 'crash'
    $broken = New-Copy 'broken'
    Remove-Item -LiteralPath (Join-Path $broken 'data\guards.json')
    # Started from the folder of another copy, it still has to use its own files.
    $lockedRun = Start-Game $locked '--frames 5'
    $brokenRun = Start-Game $broken '--frames 5' $first
    $crashRun = Start-Game $crash '--crash-test --frames 60'

    $exit = Wait-Game $lockedRun
    Test-That 'logs to the user folder if it must' ($exit -eq 0 -and (Test-Path -LiteralPath (Join-Path $env:LOCALAPPDATA 'nightshift\logs\nightshift.log')))
    $exit = Wait-Game $crashRun
    $report = @(Get-ChildItem -LiteralPath (Join-Path $crash 'logs') -Filter 'crash_*.txt')
    Test-That 'a crash ends the game with an error code' ($exit -ne 0)
    Test-That 'a crash leaves a report and a dump' ($report.Count -eq 1 -and (Get-ChildItem -LiteralPath (Join-Path $crash 'logs') -Filter 'crash_*.dmp').Length -gt 10000)
    if ($report.Count -eq 1) {
        $text = Get-Content -LiteralPath $report[0].FullName -Raw
        Test-That 'the report names the version, the reason and the place' ($text -match 'NIGHTSHIFT \d+\.\d+\.\d+ stopped' -and $text -match 'bad memory access' -and $text -match 'nightshift\.exe\+0x' -and $text -match 'Crashing on purpose')
    }
    $exit = Wait-Game $brokenRun
    $log = Get-Content -LiteralPath (Join-Path $broken 'logs\nightshift.log') -Raw -ErrorAction SilentlyContinue
    Test-That 'uses its own files wherever it is started, and names a missing one' ($exit -eq 1 -and $log -match 'guards\.json')
}
finally {
    $env:PATH = $savedPath
    $env:LOCALAPPDATA = $savedLocal
    if ($Keep) { Write-Output "Kept $work" }
    elseif (Test-Path -LiteralPath $work) { Remove-Item -LiteralPath $work -Recurse -Force }
}
if ($script:failed -gt 0) { Write-Output "$script:failed checks failed"; exit 1 }
Write-Output 'All checks passed'
