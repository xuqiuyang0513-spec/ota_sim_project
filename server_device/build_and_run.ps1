# 自动编译（修复后的MinGW64命令，带网络库）
& "D:\Program Files\mingw64\bin\gcc.exe" src/*.c -I include -o server_device.exe -lws2_32

# 编译成功后自动运行服务端程序
if ($LASTEXITCODE -eq 0) {
    Write-Host "Build Success! Starting server..." -ForegroundColor Green
    .\server_device.exe
} else {
    Write-Host "Build Failed!" -ForegroundColor Red
}