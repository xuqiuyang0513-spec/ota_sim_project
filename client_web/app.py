import streamlit as st # type: ignore
import socket
import hashlib
import time
import os

# 配置页面样式
st.set_page_config(page_title="智能硬件双分区 OTA 仿真系统", page_icon="💾", layout="wide")

SERVER_IP = "127.0.0.1"
SERVER_PORT = 8080
FIRMWARE_POOL_DIR = "firmware_pool"

# 确保本地固件池目录存在并生成 dummy 固件
if not os.path.exists(FIRMWARE_POOL_DIR):
    os.makedirs(FIRMWARE_POOL_DIR)
    # 生成 v1.0.0 正常固件 (用特殊字符填充)
    with open(os.path.join(FIRMWARE_POOL_DIR, "firmware_v1.0.0.bin"), "wb") as f:
        f.write(b"A" * 1024 * 4) # 4KB 的 dummy 固件A
    # 生成 v2.0.0 升级固件
    with open(os.path.join(FIRMWARE_POOL_DIR, "firmware_v2.0.0.bin"), "wb") as f:
        f.write(b"B" * 1024 * 8) # 8KB 的 dummy 固件B

# 计算文件的 MD5
def calculate_md5(file_path):
    hasher = hashlib.md5()
    with open(file_path, 'rb') as f:
        buf = f.read()
        hasher.update(buf)
    return hasher.hexdigest()

# 与 C 服务端进行 Socket 通信的辅助函数
def send_cmd_to_server(cmd_string, data_bytes=None):
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(2.0)
        s.connect((SERVER_IP, SERVER_PORT))
        s.sendall(cmd_string.encode('utf-8'))
        
        # 如果有后续的数据流（固件流），在收到 READY 后发送
        if data_bytes:
            response = s.recv(1024).decode('utf-8')
            if response == "READY":
                s.sendall(data_bytes)
                # 等待最终重启响应
                response = s.recv(1024).decode('utf-8')
        else:
            response = s.recv(1024).decode('utf-8')
            
        s.close()
        return True, response
    except Exception as e:
        return False, f"连接服务端失败: {str(e)}"

# --- Web 界面布局 ---
st.title("💾 智能硬件 A/B 双分区 OTA 升级仿真管理后台")
st.markdown("---")

col1, col2 = st.columns([1, 2])

# 左侧控制面板：状态监控
with col1:
    st.header("🔌 设备状态监控")
    if st.button("🔄 刷新并检查当前运行版本", type="primary"):
        success, res = send_cmd_to_server("CMD_CHECK")
        if success:
            # 解析格式 VERSION:100|PARTITION:APP_A
            try:
                parts = res.split('|')
                ver = parts[0].split(':')[1]
                part = parts[1].split(':')[1]
                st.success(f"连接成功！")
                st.metric(label="当前设备运行分区", value=part)
                st.metric(label="当前固件内部版本号", value=f"v{int(ver)/100:.1f}")
            except:
                st.warning(f"解析响应失败: {res}")
        else:
            st.error(res)
            st.info("💡 提示：请确保 C 语言服务端已经运行并处于监听状态！")

    st.markdown("---")
    st.header("🚨 异常注入测试（模拟升级失败）")
    st.write("在真实硬件中，若新固件启动时崩溃，Bootloader 会触发回滚。")
    if st.button("💥 强行向硬件注入异常崩溃指令", type="secondary"):
        success, res = send_cmd_to_server("CMD_SIM_ERR")
        
        if success and "CRASH_OK" in res:
            st.warning("💥 崩溃指令已下发！C 服务端进程已异常中止。")
            st.info("💡 此时请重新在控制台运行 C 服务端（模拟用户重新上电重启），你将亲眼见证 Bootloader 的自动回滚逻辑！")
        else:
            st.error(f"注入失败: {res}")

# 右侧控制面板：升级管理
with col2:
    st.header("📦 固件分发与部署")
    
    # 扫描固件池
    firmwares = [f for f in os.listdir(FIRMWARE_POOL_DIR) if f.endswith('.bin')]
    selected_fw = st.selectbox("请选择要分发推送的固件包：", firmwares)
    
    if selected_fw:
        fw_path = os.path.join(FIRMWARE_POOL_DIR, selected_fw)
        fw_size = os.path.getsize(fw_path)
        fw_md5 = calculate_md5(fw_path)
        
        # 展示固件元数据（项目需求：3.校验 MD5/SHA256）
        st.info(f"**固件元数据解析完成：**\n* 固件大小: `{fw_size}` 字节\n* MD5 校验和: `{fw_md5}`")
        
        if st.button("🚀 开始推送 OTA 升级", use_container_width=True):
            with st.spinner("正在读取固件并建立安全的 TCP 传输通道..."):
                with open(fw_path, 'rb') as f:
                    fw_bytes = f.read()
                
                # 协议包装：CMD_START|size|md5
                cmd = f"CMD_START|{fw_size}|{fw_md5}"
                
                # 开始传输
                success, res = send_cmd_to_server(cmd, data_bytes=fw_bytes)
                
                if success and "REBOOT_ING" in res:
                    st.success("🎉 固件下载完成，MD5 校验通过！")
                    st.warning("🤖 仿真受控端已收到指令，正在执行[模拟重启切换分区]...")
                    
                    # 模拟进度条动画
                    progress_bar = st.progress(0)
                    for percent_complete in range(100):
                        time.sleep(0.01)
                        progress_bar.progress(percent_complete + 1)
                        
                    st.info("💡 此时请去看一眼 C 语言服务端的终端窗口，它应该已经完成重启，并无缝切换到了新分区运行！")
                else:
                    st.error(f"升级终止：{res}")