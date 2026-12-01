param([ValidateSet("mock","real")] [string]$Mode, [switch]$Check)
$ErrorActionPreference="Stop"
try {
    $root=$PSScriptRoot
    $exe=$env:CARROTTD_EXE
    if (!$exe) {
        $candidates=@("$root/play/CarrotTD.exe")
        foreach ($build in Get-ChildItem $root -Directory -Filter "build*") {
            foreach ($sub in "", "Release/", "Debug/", "RelWithDebInfo/") {
                $candidate=Join-Path $build.FullName ("${sub}CarrotTD.exe")
                if (Test-Path (Join-Path (Split-Path $candidate) "contract_mock.py")) {
                    $candidates+=$candidate
                }
            }
        }
        $exe=$candidates | Where-Object {Test-Path $_ -PathType Leaf} | Select-Object -First 1
    }
    if (!$exe -or !(Test-Path $exe -PathType Leaf)) {throw "Build CarrotTD first, or set CARROTTD_EXE to the Qt Creator build executable."}
    $exe=(Resolve-Path $exe).Path
    $folder=Split-Path $exe
    if (!(Test-Path "$folder/Qt6Core.dll")) {
        $build=$folder
        if (!(Test-Path "$build/CMakeCache.txt")) {$build=Split-Path $build}
        if (Test-Path "$build/CMakeCache.txt") {
            $cache=Get-Content "$build/CMakeCache.txt"
            $qt=$cache | Select-String '^Qt6_DIR:[^=]+=(.+)$' | Select-Object -First 1
            if ($qt) {$env:Path=(Join-Path $qt.Matches[0].Groups[1].Value "../../../bin")+";"+$env:Path}
            $cc=$cache | Select-String '^CMAKE_CXX_COMPILER:[^=]+=(.+)$' | Select-Object -First 1
            if ($cc) {$env:Path=(Split-Path $cc.Matches[0].Groups[1].Value)+";"+$env:Path}
        }
    }
    if ($Mode -eq "real") {
        if (!$env:CARROTTD_ENGINE_ROOT) {
            $parent=Get-Item $root
            while ($parent) {
                if (Test-Path (Join-Path $parent.FullName "engine/main.py")) {$env:CARROTTD_ENGINE_ROOT=$parent.FullName;break}
                $parent=$parent.Parent
            }
            if (!$env:CARROTTD_ENGINE_ROOT -and (Test-Path "$root/../../tafang-20261125/engine/main.py")) {
                $env:CARROTTD_ENGINE_ROOT=(Resolve-Path "$root/../../tafang-20261125").Path
            }
        }
        if (!$env:CARROTTD_ENGINE_ROOT -or !(Test-Path "$env:CARROTTD_ENGINE_ROOT/engine/main.py")) {throw "Set CARROTTD_ENGINE_ROOT to the directory containing engine/main.py."}
    } else {
        $env:CARROTTD_ENGINE_ROOT=""
        if (!(Test-Path "$folder/contract_mock.py")) {throw "Missing contract_mock.py beside the executable."}
    }
    if ($Check) {Write-Output "$exe | $Mode | $env:CARROTTD_ENGINE_ROOT";exit 0}
    Start-Process -FilePath $exe -WorkingDirectory $folder -ArgumentList "--contract"
} catch {Write-Host $_.Exception.Message;exit 1}
