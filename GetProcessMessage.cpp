#include "GetProcessMessage.h"

DWORD GetProcessMessage::getProcessIDByName(const TCHAR* processName)
{
	HANDLE handle;	 //定义CreateToolhelp32Snapshot系统快照句柄 
	handle = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);//获得系统快照句柄 
	PROCESSENTRY32* info;	 //定义PROCESSENTRY32结构字指  

	//PROCESSENTRY32  结构的 dwSize 成员设置成 sizeof(PROCESSENTRY32) 

	info = new PROCESSENTRY32;

	info->dwSize = sizeof(PROCESSENTRY32);

	//调用一次 Process32First 函数，从快照中获取进程列表 

	Process32First(handle, info);

	//重复调用 Process32Next，直到函数返回 FALSE 为止 

	while (Process32Next(handle, info) != FALSE)
	{

		info->szExeFile;     //指向进程名字 

		//比较字符串是否相同 
		if (_tcsicmp(processName, info->szExeFile) == 0)
		{
			CloseHandle(handle);
			return info->th32ProcessID;
		}
	}
	//关闭句柄
	CloseHandle(handle);
	return DWORD();
}

HWND GetProcessMessage::getProcessHandleByName(const TCHAR* processName)
{
	ProcessWindow procWin;
	procWin.dwProcessId = getProcessIDByName(processName);
	procWin.hwndWindow = nullptr;

	EnumWindows(EnumWindowCallBack, (LPARAM)&procWin);
	return procWin.hwndWindow;
}

BOOL GetProcessMessage::EnumWindowCallBack(HWND hWnd, LPARAM lParam)
{
	DWORD processId = 0;

	if (GetWindowThreadProcessId(hWnd, &processId))
	{
		// 分配足够大的缓冲区来存储窗口标题
		const int MAX_TITLE_LENGTH = 255;
		WCHAR windowTitle[MAX_TITLE_LENGTH];

		// 调用 GetWindowTextW 来获取窗口标题
		int result = GetWindowTextW(hWnd, windowTitle, MAX_TITLE_LENGTH);

		ProcessWindow* dataPtr = (ProcessWindow*)lParam;
		if (processId == dataPtr->dwProcessId && IsWindowVisible(hWnd))
		{
			dataPtr->hwndWindow = hWnd;
		}

		return TRUE;
	}

	return FALSE;
}
