@echo off
chcp 65001 >nul
title 放行 ENV Station 8765（需要管理员）
echo.
echo  本脚本会做两件事：
echo    1) 在 Windows 防火墙放行入站 TCP 8765
echo    2) 显示本机局域网 IPv4，手机用它访问
echo.
net session >nul 2>&1
if errorlevel 1 (
  echo  需要管理员权限：请右键此脚本 -^> “以管理员身份运行”
  echo.
  pause
  exit /b 1
)

netsh advfirewall firewall delete rule name="ENV Station 8765" >nul 2>&1
netsh advfirewall firewall add rule name="ENV Station 8765" dir=in action=allow protocol=TCP localport=8765 profile=any
if errorlevel 1 (
  echo  放行失败，请手动在“高级安全 Windows Defender 防火墙 -^> 入站规则 -^> 新建规则”里放行 TCP 8765。
) else (
  echo  已放行 TCP 8765。
)

echo.
echo  ---- 本机局域网地址 ----
for /f "tokens=2 delims=:" %%a in ('ipconfig ^| findstr /c:"IPv4"') do echo    %%a
echo.
echo  手机连同一个 Wi-Fi（或电脑热点），浏览器访问：
echo    http://本机IP:8765/
echo.
pause
