$sourceFiles = Get-ChildItem 'src\*.c' | ForEach-Object { $_.FullName }
Write-Host 'COUNT=' $sourceFiles.Count
Write-Host 'FILES='
$sourceFiles | ForEach-Object { Write-Host $_ }
$gcc = 'D:\Program Files\msys64\ucrt64\bin\gcc.exe'
$compileArgs = @('-g','-Wall','-I','include') + $sourceFiles + @('-lws2_32','-o','ota_server.exe')
Write-Host 'ARGCOUNT=' $compileArgs.Count
$compileArgs | ForEach-Object { Write-Host "ARG=$_ (type=$($_.GetType().FullName))" }
& $gcc @compileArgs 2>&1 | Tee-Object compile_errors_manual.txt
Write-Host 'LAST=' $LASTEXITCODE
if (Test-Path compile_errors_manual.txt) { Get-Content compile_errors_manual.txt | ForEach-Object { Write-Host 'ERR:' $_ } }

Write-Host '--- STARTPROCESS RUN ---'
Start-Process -FilePath $gcc -ArgumentList $compileArgs -NoNewWindow -Wait -RedirectStandardOutput 'stdout_sp.txt' -RedirectStandardError 'stderr_sp.txt'
Write-Host 'SP LAST=' $LASTEXITCODE
if (Test-Path stdout_sp.txt) { Get-Content stdout_sp.txt | ForEach-Object { Write-Host 'SP OUT:' $_ } }
if (Test-Path stderr_sp.txt) { Get-Content stderr_sp.txt | ForEach-Object { Write-Host 'SP ERR:' $_ } }
