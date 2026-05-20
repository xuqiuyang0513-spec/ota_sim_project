import struct, os, socket, subprocess, time
base = r'd:\Project\VScode_Project\ota_sim_project\server_device'
flash = os.path.join(base, 'flash.bin')
exe = os.path.join(base, 'server_device.exe')

if not os.path.exists(flash):
    with open(flash, 'wb') as f:
        f.write(b'\xff' * 1024 * 1024)


def write_flag(current, upgrade, status, src=100, target=200, size=8192, md5=b'0' * 32):
    with open(flash, 'r+b') as f:
        f.seek(0x10000)
        data = struct.pack('<BBBIII', current, upgrade, status, src, target, size) + md5.ljust(33, b'\x00')
        f.write(data)


def read_flag():
    with open(flash, 'rb') as f:
        f.seek(0x10000)
        d = f.read(48)
    current, upgrade, status, src, target, size = struct.unpack('<BBBIII', d[:1+1+1+4+4+4])
    md5 = d[16:49].rstrip(b'\x00')
    return current, upgrade, status, src, target, size, md5

print('initial flag', read_flag())
write_flag(1, 1, 0, md5=b'1234567890abcdef1234567890abcdef')
print('setup B state', read_flag())

# run server, send CMD_START, get REBOOT_ING
p = subprocess.Popen([exe], cwd=base, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
while True:
    line = p.stdout.readline()
    if not line:
        break
    print('S>', line.strip())
    if '监听端口' in line:
        break
s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.connect(('127.0.0.1', 8080))
s.sendall(b'CMD_START|8|0123456789abcdef0123456789abcdef')
resp = s.recv(1024)
print('send start resp', resp)
if resp == b'READY':
    s.sendall(b'ABCDEFGH')
    resp2 = s.recv(1024)
    print('final resp', resp2)
s.close()
p.wait(timeout=10)
print('after first upgrade flag', read_flag())

# start server again for APPA
p = subprocess.Popen([exe], cwd=base, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
while True:
    line = p.stdout.readline()
    if not line:
        break
    print('S2>', line.strip())
    if '当前正在运行' in line:
        print('boot2 output', line.strip())
    if '监听端口' in line:
        break
# inject crash
s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.connect(('127.0.0.1', 8080))
s.sendall(b'CMD_SIM_ERR')
print('crash resp', s.recv(1024))
s.close()
print('after crash flag', read_flag())
p.wait(timeout=10)

# restart for rollback
p = subprocess.Popen([exe], cwd=base, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
while True:
    line = p.stdout.readline()
    if not line:
        break
    print('S3>', line.strip())
    if '当前正在运行' in line:
        print('boot3 output', line.strip())
    if '监听端口' in line:
        break
p.terminate()
print('final flag', read_flag())
