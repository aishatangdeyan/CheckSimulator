/*****************************************************************//**
 * \file   WindowSnapshot.h
 * \brief  通过HWND获取窗口快照
 * 
 * \author sugar
 * \date   November 2025
 *********************************************************************/

#include <Windows.h>
#include <QObject>
#include <QTimer>
#include <QImage>
#include <QColor>

/*
* 添加功能: 异步
*/
class WindowSnapshot : public QObject
{
	Q_OBJECT
public:
	enum class WindowModel
	{
		SingleWindow,			//单窗口
		CombinationWindow		//组合窗口
	};
public:
	WindowSnapshot(QObject* parent = nullptr);

	//验证并预处理窗口 可以单独使用这个函数 并再次对窗口处理
	bool validateAndPrepareWindow(HWND hwnd);
	//根据WindowModel获取窗口快照（主接口）
	QImage captureWindow(HWND hwnd);

	//保存快照到文件
	bool saveSnapshot(HWND hwnd, const QString& fileName);

	//设置窗口模式
	void setWindowModel(WindowModel windowModel);
	//设置是否处理最小化窗口
	void setHandleMinimizedWindows(bool enable);
	//设置窗口放置位置(前台还是后台)
	void setMinimizedWindowPosition(bool bringToFront);
	//设置窗口大小 -1为不设置
	void setSize(int width, int height);
private:
	//单窗口快照方法
	QImage captureSingleWindow(HWND hwnd);
	QImage captureSingleWindowWithPrintWindow(HWND hwnd);

	//组合窗口快照方法  
	QImage captureCompositeWindow(HWND hwnd);
	QImage captureWindowWithEnumChildWindows(HWND hwnd);

	//调整窗口大小
	void reSize(HWND hwnd);
private:
	WindowModel m_WindowModel;
	bool m_handleMinimized;		// 是否处理最小化窗口
	bool m_bringToFront;		// 恢复后是否放到前台

	int m_width;
	int m_height;

	int m_sleepTime;
};