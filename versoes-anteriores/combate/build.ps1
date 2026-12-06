param([string]$CompilerRoot='D:\IDEs\Dev-Cpp')
$ErrorActionPreference='Stop'
$gcc=Join-Path $CompilerRoot 'bin\gcc.exe'
$ld=Join-Path $CompilerRoot 'mingw32\bin\ld.exe'
$workspace=Split-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) -Parent
$build=Join-Path $workspace 'work\combat-build'
New-Item -ItemType Directory -Force $build | Out-Null
$objects=@()
foreach($unit in 'hook','buffer','trampoline','hde\hde32'){
 $obj=Join-Path $build ($unit.Replace('\','-')+'.o')
 & $gcc -std=gnu99 -O2 -D_WIN32_WINNT=0x0501 -include "$PSScriptRoot\compat.h" -c "$PSScriptRoot\vendor\minhook\src\$unit.c" -o $obj
 if($LASTEXITCODE -ne 0){throw "Compile failed: $unit"};$objects+=$obj
}
& $gcc -std=gnu99 -O2 -D_WIN32_WINNT=0x0501 -include "$PSScriptRoot\compat.h" -c "$PSScriptRoot\PartnerInput.c" -o "$build\partner.o"
if($LASTEXITCODE -ne 0){throw 'Partner compile failed'}
$lib=Join-Path $CompilerRoot 'lib';$gccLib=Join-Path $lib 'gcc\mingw32\3.4.2'
& $ld --shared --kill-at -e '_DllMain@12' -o "$PSScriptRoot\RE6.PartnerInput.dll" "$build\partner.o" $objects ('-L'+$lib) ('-L'+$gccLib) -lkernel32 -luser32 -lmsvcrt -lgcc
if($LASTEXITCODE -ne 0){throw 'DLL link failed'}
