// ============================================================
// MFC 集成示例代码
// 在 CbeamStabilizerDlg 类中添加以下代码
// ============================================================

// 在 CbeamStabilizerDlg.h 中添加：
// void OnBnClickedProcessButton();  // 按钮点击事件处理函数

// 在 CbeamStabilizerDlg.cpp 中添加：

#include <windows.h>
#include <shellapi.h>
#include <string>

// 假设你的对话框类中有成员变量：
// CString m_file_path;  // .asc 文件路径

void CbeamStabilizerDlg::OnBnClickedProcessButton()
{
    // 1. 检查文件路径是否有效
    if (m_file_path.IsEmpty())
    {
        AfxMessageBox(_T("请先选择 .asc 文件！"), MB_OK | MB_ICONWARNING);
        return;
    }

    // 检查文件是否存在
    if (GetFileAttributes(m_file_path) == INVALID_FILE_ATTRIBUTES)
    {
        CString msg;
        msg.Format(_T("文件不存在：\n%s"), m_file_path);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
        return;
    }

    // 2. 获取 Python 解释器路径（根据你的环境调整）
    CString pythonExe = _T("python");  // 或者完整路径，如 _T("C:\\Python39\\python.exe")
    
    // 3. 获取 Python 脚本路径（假设脚本在项目目录下）
    CString scriptPath = _T("process_asc_file.py");
    // 或者使用绝对路径：
    // CString scriptPath = _T("C:\\YourProjectPath\\process_asc_file.py");

    // 4. 构建命令行参数
    CString cmdLine;
    cmdLine.Format(_T("\"%s\" \"%s\" \"%s\""), 
                  pythonExe, 
                  scriptPath, 
                  m_file_path);

    // 5. 创建进程执行 Python 脚本
    STARTUPINFO si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;  // 隐藏控制台窗口

    BOOL success = CreateProcess(
        NULL,                    // 应用程序名（NULL 表示使用命令行）
        cmdLine.GetBuffer(),     // 命令行
        NULL,                    // 进程安全属性
        NULL,                    // 线程安全属性
        FALSE,                   // 句柄继承
        0,                       // 创建标志
        NULL,                    // 环境变量
        NULL,                    // 当前目录
        &si,                     // 启动信息
        &pi                      // 进程信息
    );

    cmdLine.ReleaseBuffer();

    if (!success)
    {
        DWORD error = GetLastError();
        CString msg;
        msg.Format(_T("无法启动 Python 进程！\n错误代码：%d"), error);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
        return;
    }

    // 6. 等待进程完成（可选：可以显示进度条）
    WaitForSingleObject(pi.hProcess, INFINITE);

    // 7. 检查退出代码
    DWORD exitCode;
    GetExitCodeProcess(pi.hProcess, &exitCode);

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    if (exitCode == 0)
    {
        // 成功：确定输出目录并提示用户
        CString ascDir = m_file_path.Left(m_file_path.ReverseFind(_T('\\')) + 1);
        CString outputDir = ascDir + _T("bs_output");
        
        CString msg;
        msg.Format(_T("处理完成！\n结果已保存到：\n%s"), outputDir);
        AfxMessageBox(msg, MB_OK | MB_ICONINFORMATION);
        
        // 可选：打开输出文件夹
        // ShellExecute(NULL, _T("open"), outputDir, NULL, NULL, SW_SHOWNORMAL);
    }
    else
    {
        // 失败：显示错误信息
        CString msg;
        msg.Format(_T("处理失败！\n退出代码：%d\n\n请检查 Python 环境和脚本路径。"), exitCode);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
    }
}

// ============================================================
// 替代方案：使用 ShellExecute（更简单，但无法捕获输出）
// ============================================================

void CbeamStabilizerDlg::OnBnClickedProcessButton_Alternative()
{
    if (m_file_path.IsEmpty())
    {
        AfxMessageBox(_T("请先选择 .asc 文件！"), MB_OK | MB_ICONWARNING);
        return;
    }

    if (GetFileAttributes(m_file_path) == INVALID_FILE_ATTRIBUTES)
    {
        CString msg;
        msg.Format(_T("文件不存在：\n%s"), m_file_path);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
        return;
    }

    CString pythonExe = _T("python");
    CString scriptPath = _T("process_asc_file.py");
    
    CString cmdLine;
    cmdLine.Format(_T("\"%s\" \"%s\" \"%s\""), pythonExe, scriptPath, m_file_path);

    // 使用 ShellExecute 执行（会显示控制台窗口）
    HINSTANCE hInst = ShellExecute(
        NULL,
        _T("open"),
        pythonExe,
        cmdLine,
        NULL,
        SW_SHOWNORMAL
    );

    if ((INT_PTR)hInst <= 32)
    {
        AfxMessageBox(_T("无法启动 Python 进程！"), MB_OK | MB_ICONERROR);
    }
}

// ============================================================
// 如果需要捕获 Python 输出（推荐用于调试）
// ============================================================

void CbeamStabilizerDlg::OnBnClickedProcessButton_WithOutput()
{
    if (m_file_path.IsEmpty())
    {
        AfxMessageBox(_T("请先选择 .asc 文件！"), MB_OK | MB_ICONWARNING);
        return;
    }

    if (GetFileAttributes(m_file_path) == INVALID_FILE_ATTRIBUTES)
    {
        CString msg;
        msg.Format(_T("文件不存在：\n%s"), m_file_path);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
        return;
    }

    CString pythonExe = _T("python");
    CString scriptPath = _T("process_asc_file.py");
    
    CString cmdLine;
    cmdLine.Format(_T("\"%s\" \"%s\" \"%s\""), pythonExe, scriptPath, m_file_path);

    STARTUPINFO si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    
    // 创建管道捕获输出
    SECURITY_ATTRIBUTES sa = { sizeof(sa), NULL, TRUE };
    HANDLE hReadPipe, hWritePipe;
    CreatePipe(&hReadPipe, &hWritePipe, &sa, 0);
    
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = hWritePipe;
    si.hStdError = hWritePipe;
    si.wShowWindow = SW_HIDE;

    BOOL success = CreateProcess(
        NULL,
        cmdLine.GetBuffer(),
        NULL,
        NULL,
        TRUE,
        0,
        NULL,
        NULL,
        &si,
        &pi
    );

    cmdLine.ReleaseBuffer();
    CloseHandle(hWritePipe);

    if (!success)
    {
        CloseHandle(hReadPipe);
        AfxMessageBox(_T("无法启动 Python 进程！"), MB_OK | MB_ICONERROR);
        return;
    }

    // 读取输出
    CString output;
    char buffer[4096];
    DWORD bytesRead;
    
    while (ReadFile(hReadPipe, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
    {
        buffer[bytesRead] = '\0';
        output += CString(buffer);
    }

    CloseHandle(hReadPipe);
    WaitForSingleObject(pi.hProcess, INFINITE);

    DWORD exitCode;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    // 显示结果
    if (exitCode == 0)
    {
        CString msg;
        msg.Format(_T("处理完成！\n\n输出：\n%s"), output);
        AfxMessageBox(msg, MB_OK | MB_ICONINFORMATION);
    }
    else
    {
        CString msg;
        msg.Format(_T("处理失败！\n退出代码：%d\n\n错误信息：\n%s"), exitCode, output);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
    }
}
