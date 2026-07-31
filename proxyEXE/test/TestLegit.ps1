$clsid = New-Object Guid("{716f8ad7-eb70-4c02-8d0a-16209c448ec2}")
$type = [Type]::GetTypeFromCLSID($clsid)
$obj = [Activator]::CreateInstance($type)