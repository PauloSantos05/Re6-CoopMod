Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public class NativeCapture {
[DllImport("kernel32",SetLastError=true)] public static extern IntPtr OpenProcess(uint access,bool inherit,int pid);
[DllImport("kernel32",SetLastError=true)] public static extern bool ReadProcessMemory(IntPtr h,IntPtr address,byte[] data,int size,out IntPtr read);
[DllImport("kernel32",SetLastError=true)] public static extern bool WriteProcessMemory(IntPtr h,IntPtr address,byte[] data,int size,out IntPtr written);
[DllImport("kernel32")] public static extern bool CloseHandle(IntPtr h);
}
"@
$p=Get-Process BH6
$b=$p.MainModule.BaseAddress.ToInt64()
$h=[NativeCapture]::OpenProcess(0x1038,$false,$p.Id)
if(!$h.ToInt64()){throw "OpenProcess failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"}
function word([long]$a){$buf=[byte[]]::new(4);$n=[IntPtr]::Zero;if(![NativeCapture]::ReadProcessMemory($h,[IntPtr]$a,$buf,4,[ref]$n)){throw "Read failed at $a"};[BitConverter]::ToUInt32($buf,0)}
function writeMode([long]$address,[int]$value){
 $n=[IntPtr]::Zero
 if(![NativeCapture]::WriteProcessMemory($h,[IntPtr]$address,[BitConverter]::GetBytes($value),4,[ref]$n) -or $n.ToInt64() -ne 4){throw 'Falha ao alterar modo'}
}
$stopFile=Join-Path $PSScriptRoot "coop-nativo.stop"
if(Test-Path $stopFile){Remove-Item -LiteralPath $stopFile}
$changed=@()
try {
 if((Get-FileHash -LiteralPath $p.Path).Hash -ne '72b52d06a1c878a6d66701b192a47557bd844a0473d6f3cafb0c736144235f74'){throw 'Versao diferente'}
 $g=word ($b+0x13c5454);$t=word ($b+0x13c6468)
 $slot=word ($g+0x874);$first=word ($g+0x870)
 if((word ($g+0x86c)) -ne 1 -or $slot -gt 7 -or $first -gt 7 -or $slot -eq $first){throw 'Entre em uma campanha cooperativa local'}
 $e=word ($t+0x24+4*$slot);$a=word ($e+0x4e50)
 function owned {((word ($b+0x13c6468)) -eq $t -and (word ($t+0x24+4*$slot)) -eq $e -and (word ($e+0x4e50)) -eq $a -and (word ($a+0x40)) -eq $e)}
 if(!(owned) -or (word ($a+0xce8)) -ne 1 -or !(word ($a+0x470))){throw 'Estado de P2 incompativel'}
 foreach($addr in @(($e+0x4e90),($a+0x474))){if((word $addr) -ne 0){throw 'Estado inicial inesperado'}}
 foreach($addr in @(($e+0x4e90),($a+0x474))){writeMode $addr 1;$changed+=$addr}
 'Teste ativo. Mova apenas P2 e teste mirar.'
 $positions=@{};$buttons=@{}
 while(!$p.HasExited -and !(Test-Path $stopFile)){
 if(!(owned) -or (word ($g+0x874)) -ne $slot -or (word ($a+0xce8)) -ne 1){throw 'A cena ou o controle mudou'}
 if((word ($g+0x86c)) -ne 1){break}
 Start-Sleep -Milliseconds 100
 }

} finally {
 if($changed.Count -and !$p.HasExited -and (owned)){foreach($addr in $changed){if((word $addr) -eq 1){writeMode $addr 0}}}
 [void][NativeCapture]::CloseHandle($h)
}

