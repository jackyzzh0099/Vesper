$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
g++ -O2 -static icon.cpp -o icon.exe
if($LASTEXITCODE){throw "icon build failed"}
.\icon.exe
if($LASTEXITCODE){throw "icon export failed"}
windres light.rc -O coff -o light.o
if($LASTEXITCODE){throw 'windres failed'}
g++ -std=c++20 -O2 -Wall -Wextra -static -s tests.cpp -o tests.exe -lwbemuuid -lole32 -loleaut32 -luuid
if($LASTEXITCODE){throw 'tests build failed'}
.\tests.exe
if($LASTEXITCODE){throw 'tests failed'}
g++ -std=c++20 -O2 -Wall -Wextra -static -s worker-tests.cpp -lole32 -lruntimeobject -o worker-tests.exe
if($LASTEXITCODE){throw 'worker tests build failed'}
.\worker-tests.exe
if($LASTEXITCODE){throw 'worker tests failed'}
g++ -std=c++20 -O2 -Wall -Wextra -static -s mode-tests.cpp -lole32 -lruntimeobject -o mode-tests.exe
if($LASTEXITCODE){throw 'mode tests build failed'}
.\mode-tests.exe
if($LASTEXITCODE){throw 'mode tests failed'}
g++ -std=c++20 -Os -Wall -Wextra -ffunction-sections -fdata-sections -static -s -DUNICODE power-tests.cpp '-Wl,--gc-sections' -o power-tests.exe -lwbemuuid -lole32 -loleaut32 -ldwmapi -lwtsapi32 -lpowrprof -lshell32 -ladvapi32 -luuid -lgdi32 -lcomctl32 -lruntimeobject -lpdh
if($LASTEXITCODE){throw 'power tests build failed'}
.\power-tests.exe
if($LASTEXITCODE){throw 'power tests failed'}
g++ -std=c++20 -Os -Wall -Wextra -ffunction-sections -fdata-sections -static -s -municode -mwindows main.cpp light.o '-Wl,--gc-sections' -o Vesper.exe -lwbemuuid -lole32 -loleaut32 -ldwmapi -lwtsapi32 -lpowrprof -lshell32 -ladvapi32 -luuid -lgdi32 -lcomctl32 -lruntimeobject -lpdh
if($LASTEXITCODE){throw 'build failed'}
Get-Item Vesper.exe | Select-Object FullName,Length
# Run .\update-tests.ps1 separately for isolated updater installation/rollback tests.

# g++ -std=c++20 -Os -Wall -Wextra -ffunction-sections -fdata-sections -static -s diagnose.cpp -o diagnose.exe -lwbemuuid -lole32 -loleaut32 -ldwmapi -lwtsapi32 -lpowrprof -lshell32 -ladvapi32 -luuid -lgdi32 -lcomctl32 -lruntimeobject -lpdh -DUNICODE
