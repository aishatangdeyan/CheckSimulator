#pragma once

#include <Windows.h>
#include <psapi.h>
#include <TlHelp32.h>
#include <tchar.h>
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "user32.lib")

class GetProcessMessage
{
	struct ProcessWindow
	{
		DWORD dwProcessId;
		HWND hwndWindow;
	};
public:
	//通过程序名字获取进程ID
	DWORD getProcessIDByName(const TCHAR* processName);
	//通过程序名字获取进程句柄
	HWND getProcessHandleByName(const TCHAR* processName);
private:
	//定义回调函数
	static BOOL CALLBACK EnumWindowCallBack(HWND hWnd, LPARAM lParam);
};

