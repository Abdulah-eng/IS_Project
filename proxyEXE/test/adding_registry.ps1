$clsid = "{716f8ad7-eb70-4c02-8d0a-16209c448ec2}"
$path = "HKLM:\Software\Classes\CLSID\$clsid"
New-Item -Path $path -Force
Set-ItemProperty -Path $path -Name "(default)" -Value "Dummy COM Server"
New-Item -Path "$path\LocalServer32" -Force
Set-ItemProperty -Path "$path\LocalServer32" -Name "(default)" -Value "C:\Users\abdul\Downloads\projects\Auto-COM\proxyEXE\test\DummyServer.exe"