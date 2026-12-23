param(
    [string]$Qt = "$PSScriptRoot\..\.tools\Qt\6.8.3\mingw_64",
    [string]$MinGW = "$PSScriptRoot\..\.tools\Qt\Tools\mingw1310_64"
)
$ErrorActionPreference = "Stop"
$Qt = (Resolve-Path -LiteralPath $Qt).Path
$MinGW = (Resolve-Path -LiteralPath $MinGW).Path
$originalPath = $env:Path
$build = Join-Path $PSScriptRoot "build"
$dist = Join-Path $PSScriptRoot "dist"
function Invoke-BuildCommand {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with code $LASTEXITCODE" }
}
try {
    $env:Path = "$MinGW\bin;$Qt\bin;$env:Path"
    Invoke-BuildCommand "cmake" @("-S",$PSScriptRoot,"-B",$build,"-G","Ninja","-DCMAKE_BUILD_TYPE=Release","-DCMAKE_PREFIX_PATH=$Qt")
    Invoke-BuildCommand "cmake" @("--build",$build,"--parallel","6")
    Invoke-BuildCommand "ctest" @("--test-dir",$build,"--output-on-failure")
    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    Copy-Item -LiteralPath "$build\DeedTrip.exe" -Destination $dist -Force
    Invoke-BuildCommand "windeployqt" @("--release","--no-translations","--no-opengl-sw","--no-system-d3d-compiler","--no-compiler-runtime","$dist\DeedTrip.exe")
    foreach ($dll in "libstdc++-6.dll","libgcc_s_seh-1.dll","libwinpthread-1.dll") {
        Copy-Item -LiteralPath "$MinGW\bin\$dll" -Destination $dist -Force
    }
    $licenses = New-Item -ItemType Directory -Force -Path "$dist\licenses"
    foreach ($part in "gcc","mingw-w64","winpthreads") {
        if (Test-Path -LiteralPath "$MinGW\licenses\$part") {
            Copy-Item -LiteralPath "$MinGW\licenses\$part" -Destination $licenses -Recurse -Force
        }
    }
    $readmes = @("$PSScriptRoot\README.md", "$PSScriptRoot\README.zh-CN.md")
    Copy-Item -LiteralPath $readmes -Destination $dist -Force
    $docs = New-Item -ItemType Directory -Force -Path "$dist\docs"
    Copy-Item -LiteralPath "$PSScriptRoot\docs\board.png" -Destination $docs -Force
    Compress-Archive -Path "$dist\*" -DestinationPath "$PSScriptRoot\DeedTrip-Windows-x64.zip" -Force
    $source = @("src","assets","tests","docs",".gitattributes",".clang-format",".gitignore","build.ps1","CMakeLists.txt") |
        ForEach-Object { Join-Path $PSScriptRoot $_ }
    Compress-Archive -LiteralPath ($source + $readmes) -DestinationPath "$PSScriptRoot\DeedTrip-source.zip" -Force
    Write-Host "Ready: $dist\DeedTrip.exe"
} finally {
    $env:Path = $originalPath
}
