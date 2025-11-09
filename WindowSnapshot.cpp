#include "WindowSnapshot.h"

#include <QDebug>
#include <QPainter>
#include <QThread>

WindowSnapshot::WindowSnapshot(QObject* parent)
	: QObject(parent)
{
	//默认为单窗口模式
	m_WindowModel = WindowModel::SingleWindow;
	m_handleMinimized = false;	// 默认不处理最小化窗口
	m_bringToFront = false;		// 默认恢复到后台

	//默认不调整窗口大小
	m_width = -1;
	m_height = -1;

	m_sleepTime = 800;
}

bool WindowSnapshot::validateAndPrepareWindow(HWND hwnd)
{
	Sleep(m_sleepTime);
	if (!hwnd || !IsWindow(hwnd))
	{
		qWarning() << "无效的窗口句柄";
		return false;
	}

	// 检查窗口可见性
	if (!IsWindowVisible(hwnd))
	{
		qDebug() << "窗口不可见";
		return false;
	}

	// 检查窗口是否最小化
	bool isMinimized = IsIconic(hwnd);
	if (isMinimized)
	{
		qDebug() << "窗口处于最小化状态";

		if (!m_handleMinimized)
		{
			qDebug() << "已配置不处理最小化窗口，跳过截图";
			return false;
		}

		// 恢复最小化窗口
		qDebug() << "恢复最小化窗口...";
		if (m_bringToFront)
		{
			// 恢复到前台
			ShowWindow(hwnd, SW_RESTORE);
			SetForegroundWindow(hwnd);
			qDebug() << "窗口已恢复到前台";
		}
		else
		{
			// 恢复到后台（不激活）
			ShowWindow(hwnd, SW_RESTORE);
			SetWindowPos(hwnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
			qDebug() << "窗口已恢复到后台";
		}

		// 等待窗口完成恢复
		Sleep(m_sleepTime);
	}

	// 重新设置大小
	reSize(hwnd);

	return true;
}
QImage WindowSnapshot::captureWindow(HWND hwnd)
{
	if (!validateAndPrepareWindow(hwnd))
	{
		return QImage();
	}

	QImage snapshot = QImage();
	switch (m_WindowModel)
	{
		case WindowSnapshot::WindowModel::SingleWindow:
		{
			snapshot = captureSingleWindow(hwnd);
			if (snapshot.isNull())
				snapshot = captureSingleWindowWithPrintWindow(hwnd);
			break;
		}
		case WindowSnapshot::WindowModel::CombinationWindow:
		{
			snapshot = captureCompositeWindow(hwnd);
			if (snapshot.isNull())
				snapshot = captureWindowWithEnumChildWindows(hwnd);
			break;
		}
	}

	return snapshot;
}

QImage WindowSnapshot::captureSingleWindow(HWND hwnd)
{
	if (!hwnd || !IsWindow(hwnd))
	{
		qWarning() << "无效的窗口句柄";
		return QImage();
	}

	// 再次检查窗口可见性（防止在恢复过程中出现问题）
	if (!IsWindowVisible(hwnd) || IsIconic(hwnd))
	{
		qWarning() << "窗口不可见或仍处于最小化状态";
		return QImage();
	}

	// 获取窗口位置和大小 - 使用GetWindowRect获取整个窗口
	RECT rect;
	if (!GetWindowRect(hwnd, &rect))
	{
		qWarning() << "Failed to get window rect";
		return QImage();
	}

	int width = rect.right - rect.left;
	int height = rect.bottom - rect.top;

	if (width <= 0 || height <= 0)
	{
		qWarning() << "无效的宽和高";
		return QImage();
	}

	// 获取窗口设备上下文
	HDC hdcWindow = GetDC(hwnd);
	HDC hdcMem = CreateCompatibleDC(hdcWindow);
	HBITMAP hBitmap = CreateCompatibleBitmap(hdcWindow, width, height);

	if (!hBitmap)
	{
		qWarning() << "无法创建兼容的位图图像";
		ReleaseDC(hwnd, hdcWindow);
		DeleteDC(hdcMem);
		return QImage();
	}

	HBITMAP hOldBitmap = (HBITMAP)SelectObject(hdcMem, hBitmap);

	// 复制窗口内容到位图 - 使用整个窗口区域
	BOOL result = BitBlt(hdcMem, 0, 0, width, height, hdcWindow, 0, 0, SRCCOPY);

	if (!result)
	{
		qWarning() << "BitBlt failed, error:" << GetLastError();
		SelectObject(hdcMem, hOldBitmap);
		DeleteObject(hBitmap);
		DeleteDC(hdcMem);
		ReleaseDC(hwnd, hdcWindow);
		return QImage();
	}

	// 创建QImage并直接从位图复制数据
	QImage image(width, height, QImage::Format_ARGB32);
	image.fill(Qt::transparent); // 初始化为透明

	BITMAPINFO bmi;
	ZeroMemory(&bmi, sizeof(BITMAPINFO));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height; // 负值表示从上到下的位图
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	bmi.bmiHeader.biSizeImage = width * height * 4;

	// 直接获取位图数据到QImage
	HDC hdcScreen = GetDC(NULL);
	if (!GetDIBits(hdcScreen, hBitmap, 0, height, image.bits(), &bmi, DIB_RGB_COLORS))
	{
		qWarning() << "GetDIBits 失败, 错误原因:" << GetLastError();
	}
	ReleaseDC(NULL, hdcScreen);

	// 清理资源
	SelectObject(hdcMem, hOldBitmap);
	DeleteObject(hBitmap);
	DeleteDC(hdcMem);
	ReleaseDC(hwnd, hdcWindow);

	return image;
}
QImage WindowSnapshot::captureSingleWindowWithPrintWindow(HWND hwnd)
{
	if (!hwnd || !IsWindow(hwnd))
	{
		qWarning() << "无效的窗口句柄";
		return QImage();
	}

	RECT rect;
	if (!GetWindowRect(hwnd, &rect))
	{
		qWarning() << "获取窗口矩形失败";
		return QImage();
	}

	int width = rect.right - rect.left;
	int height = rect.bottom - rect.top;

	if (width <= 0 || height <= 0)
	{
		qWarning() << "无效的宽和高";
		return QImage();
	}

	// 创建内存DC和位图
	HDC hdcWindow = GetDC(hwnd);
	HDC hdcMem = CreateCompatibleDC(hdcWindow);
	HBITMAP hBitmap = CreateCompatibleBitmap(hdcWindow, width, height);
	HBITMAP hOldBitmap = (HBITMAP)SelectObject(hdcMem, hBitmap);

	// 使用PrintWindow - 这种方法通常更可靠
	BOOL printResult = PrintWindow(hwnd, hdcMem, PW_CLIENTONLY);
	if (!printResult)
	{
		// 如果PW_CLIENTONLY失败，尝试完整窗口
		printResult = PrintWindow(hwnd, hdcMem, 0);
	}

	// 转换到QImage
	QImage image(width, height, QImage::Format_ARGB32);

	BITMAPINFO bmi;
	ZeroMemory(&bmi, sizeof(BITMAPINFO));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	HDC hdc = CreateCompatibleDC(nullptr);
	GetDIBits(hdc, hBitmap, 0, height, image.bits(), &bmi, DIB_RGB_COLORS);

	// 清理资源
	SelectObject(hdcMem, hOldBitmap);
	DeleteObject(hBitmap);
	DeleteDC(hdcMem);
	DeleteDC(hdc);
	ReleaseDC(hwnd, hdcWindow);

	return image;
}

QImage WindowSnapshot::captureCompositeWindow(HWND hwnd)
{
	if (!hwnd || !IsWindow(hwnd))
	{
		qWarning() << "无效的窗口句柄";
		return QImage();
	}

	RECT rect;
	if (!GetWindowRect(hwnd, &rect))
	{
		qWarning() << "获取窗口矩形失败";
		return QImage();
	}

	int width = rect.right - rect.left;
	int height = rect.bottom - rect.top;

	if (width <= 0 || height <= 0)
	{
		qWarning() << "无效的宽和高";
		return QImage();
	}

	// 创建内存DC和位图
	HDC hdcScreen = GetDC(NULL);
	HDC hdcMem = CreateCompatibleDC(hdcScreen);
	HBITMAP hBitmap = CreateCompatibleBitmap(hdcScreen, width, height);
	HBITMAP hOldBitmap = (HBITMAP)SelectObject(hdcMem, hBitmap);

	// 关键：使用 PrintWindow 捕获整个窗口树
	UINT flags = PW_RENDERFULLCONTENT; // Windows 8.1+ 支持捕获所有内容
	if (!PrintWindow(hwnd, hdcMem, flags))
	{
		// 回退方案
		flags = 0;
		if (!PrintWindow(hwnd, hdcMem, flags))
		{
			SelectObject(hdcMem, hOldBitmap);
			DeleteObject(hBitmap);
			DeleteDC(hdcMem);
			ReleaseDC(NULL, hdcScreen);
			return QImage();
		}
	}

	// 转换为QImage
	QImage image(width, height, QImage::Format_ARGB32);

	BITMAPINFO bmi;
	ZeroMemory(&bmi, sizeof(BITMAPINFO));
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = width;
	bmi.bmiHeader.biHeight = -height;
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	GetDIBits(hdcScreen, hBitmap, 0, height, image.bits(), &bmi, DIB_RGB_COLORS);

	// 清理资源
	SelectObject(hdcMem, hOldBitmap);
	DeleteObject(hBitmap);
	DeleteDC(hdcMem);
	ReleaseDC(NULL, hdcScreen);

	return image;
}
QImage WindowSnapshot::captureWindowWithEnumChildWindows(HWND hwnd)
{
	if (!hwnd || !IsWindow(hwnd))
	{
		qWarning() << "无效的窗口句柄";
		return QImage();
	}

	RECT mainRect;
	if (!GetWindowRect(hwnd, &mainRect))
	{
		qWarning() << "获取窗口矩形失败";
		return QImage();
	}

	int width = mainRect.right - mainRect.left;
	int height = mainRect.bottom - mainRect.top;

	if (width <= 0 || height <= 0)
	{
		qWarning() << "无效的宽和高";
		return QImage();
	}

	// 创建主图像
	QImage compositeImage(width, height, QImage::Format_ARGB32);
	compositeImage.fill(Qt::transparent);

	QPainter painter(&compositeImage);

	// 先捕获主窗口
	QImage mainImage = captureSingleWindowWithPrintWindow(hwnd);
	if (!mainImage.isNull())
	{
		painter.drawImage(0, 0, mainImage);
	}

	// 创建持久化的pair对象
	auto childData = std::make_pair(this, &painter);

	// 枚举所有子窗口并捕获
	EnumChildWindows(hwnd, [](HWND hwndChild, LPARAM lParam) -> BOOL
		{
			auto self = reinterpret_cast<std::pair<WindowSnapshot*, QPainter*>*>(lParam);

			if (IsWindowVisible(hwndChild)) // 只处理可见窗口
			{
				RECT childRect;
				if (GetWindowRect(hwndChild, &childRect))
				{
					RECT mainRect;
					GetWindowRect(GetParent(hwndChild), &mainRect);

					// 计算相对位置
					int x = childRect.left - mainRect.left;
					int y = childRect.top - mainRect.top;
					int childWidth = childRect.right - childRect.left;
					int childHeight = childRect.bottom - childRect.top;

					// 捕获子窗口
					QImage childImage = self->first->captureSingleWindowWithPrintWindow(hwndChild);
					if (!childImage.isNull())
					{
						self->second->drawImage(x, y, childImage);
					}
				}
			}
			return TRUE; // 继续枚举
		}, (LPARAM)&childData);  // 传递局部变量的地址

	painter.end();
	return compositeImage;
}

void WindowSnapshot::reSize(HWND hwnd)
{
	if (m_width == -1 || m_height == -1 || IsIconic(hwnd))
		return;

	RECT rect;
	if (::GetWindowRect(hwnd, &rect))
	{
		int currentWidth = rect.right - rect.left;
		int currentHeight = rect.bottom - rect.top;

		//如果当前大小与目标大小不同 则调整窗口大小
		if (currentWidth != m_width || currentHeight != m_height)
		{
			::MoveWindow(hwnd, rect.left, rect.top, m_width, m_height, FALSE);

			Sleep(m_sleepTime);
		}
	}
}

bool WindowSnapshot::saveSnapshot(HWND hwnd, const QString& fileName)
{
	QImage snapshot = captureWindow(hwnd);
	if (!snapshot.isNull())
	{
		return snapshot.save(fileName);
	}
	return false;
}

void WindowSnapshot::setWindowModel(WindowModel windowModel)
{
	m_WindowModel = windowModel;
}
void WindowSnapshot::setHandleMinimizedWindows(bool enable)
{
	m_handleMinimized = enable;
}
void WindowSnapshot::setMinimizedWindowPosition(bool bringToFront)
{
	m_bringToFront = bringToFront;
}
void WindowSnapshot::setSize(int width, int height)
{
	m_width = width;
	m_height = height;
}