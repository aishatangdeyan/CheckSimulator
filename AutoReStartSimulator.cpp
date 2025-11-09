#include "AutoReStartSimulator.h"
#include "WindowSnapshot.h"

#include <QBoxLayout>
#include <QPainter>
#include <QProcess>
#include <QThread>
#include <QFileDialog>
#include <QMessageBox>
#include <QSettings>
#include <QDir>

#include <algorithm>
#include <chrono>
#include <string>
#include <tchar.h>

AutoReStartSimulator::AutoReStartSimulator(QWidget* parent)
	: QWidget(parent)
	, m_openButton(new QPushButton("打开", this))
	, m_closeButton(new QPushButton("关闭", this))
	, m_countdownAlasLabel(new QLabel("Alas检测倒计时: --:--:--", this))
	, m_countdownSimulatorLabel(new QLabel("模拟器检测倒计时: --:--:--", this))
	, m_selectPathButton(new QPushButton("选择模拟器路径", this))
	, m_pathEdit(new QLineEdit(this))
	, m_serialEdit(new QLineEdit(this))
	, m_serialLabel(new QLabel("模拟器Serial:", this))
	, m_alasTimer(new QTimer(this))
	, m_SimulatorTimer(new QTimer(this))
{
	// 设置路径编辑框为只读
	m_pathEdit->setReadOnly(true);

	// 设置串口编辑框的占位符文本
	m_serialEdit->setPlaceholderText("设置成Alas一样即可");

	QVBoxLayout* layout = new QVBoxLayout(this);
	// 模拟器选择
	QHBoxLayout* pathLayout = new QHBoxLayout();
	pathLayout->addWidget(new QLabel("模拟器路径:", this));
	pathLayout->addWidget(m_pathEdit);
	pathLayout->addWidget(m_selectPathButton);

	// 串口
	QHBoxLayout* serialLayout = new QHBoxLayout();
	serialLayout->addWidget(m_serialLabel);
	serialLayout->addWidget(m_serialEdit);

	QHBoxLayout* buttonLayout = new QHBoxLayout();
	buttonLayout->addWidget(m_openButton);
	buttonLayout->addWidget(m_closeButton);

	// 添加倒计时标签到布局顶部
	layout->addWidget(m_countdownAlasLabel);
	layout->addWidget(m_countdownSimulatorLabel);
	layout->addLayout(pathLayout);
	layout->addLayout(serialLayout);
	layout->addLayout(buttonLayout);

	this->setLayout(layout);

	//连接信号
	Connection();

	// 加载保存的设置
	loadSettings();

	// 每秒更新倒计时
	QTimer* updateTimer = new QTimer(this);
	connect(updateTimer, &QTimer::timeout, this, [this]()
		{
			if (m_alasTimer->isActive())
			{
				int remaining = m_alasTimer->remainingTime() / 1000; // 转换为秒
				int hours = remaining / 3600;
				int minutes = (remaining % 3600) / 60;
				int seconds = remaining % 60;
				m_countdownAlasLabel->setText(QString("Alas检测倒计时: %1:%2:%3")
					.arg(hours, 2, 10, QLatin1Char('0'))
					.arg(minutes, 2, 10, QLatin1Char('0'))
					.arg(seconds, 2, 10, QLatin1Char('0')));
			}
			else
			{
				m_countdownAlasLabel->setText("Alas检测倒计时: --:--:--");
			}

			if (m_SimulatorTimer->isActive())
			{
				int remaining = m_SimulatorTimer->remainingTime() / 1000; // 转换为秒
				int hours = remaining / 3600;
				int minutes = (remaining % 3600) / 60;
				int seconds = remaining % 60;
				m_countdownSimulatorLabel->setText(QString("模拟器检测倒计时: %1:%2:%3")
					.arg(hours, 2, 10, QLatin1Char('0'))
					.arg(minutes, 2, 10, QLatin1Char('0'))
					.arg(seconds, 2, 10, QLatin1Char('0')));
			}
			else
			{
				m_countdownSimulatorLabel->setText("模拟器检测倒计时: --:--:--");
			}
		});
	updateTimer->start(1000);
}
AutoReStartSimulator::~AutoReStartSimulator()
{
	close();
	saveSettings();
}

void AutoReStartSimulator::Connection()
{
	connect(m_openButton, &QPushButton::clicked, this, &AutoReStartSimulator::open);
	//connect(m_openButton, &QPushButton::clicked, this, &AutoReStartSimulator::test);
	connect(m_closeButton, &QPushButton::clicked, this, &AutoReStartSimulator::close);

	connect(m_selectPathButton, &QPushButton::clicked, this, &AutoReStartSimulator::selectSimulatorPath);
	connect(m_serialEdit, &QLineEdit::textChanged, this, &AutoReStartSimulator::onSerialTextChanged);

	// 通过检查alas 判断是需要重启
	connect(m_alasTimer, &QTimer::timeout, this, &AutoReStartSimulator::checkAlas);
	connect(m_SimulatorTimer, &QTimer::timeout, this, &AutoReStartSimulator::checkSimulator);
}

//打开和关闭没有做安全检查
void AutoReStartSimulator::open()
{
	if (m_pathEdit->text().isEmpty() || m_serialEdit->text().isEmpty())
	{
		QMessageBox::warning(this, "错误", "模拟器路径和模拟器Serial不能为空");
		return;
	}

	m_preSimulatorImage = getSimulatorImage();

	using namespace std::chrono;
	m_alasTimer->start(49s);
	m_SimulatorTimer->start(1h);

	m_selectPathButton->setEnabled(false);
	m_serialEdit->setEnabled(false);
}
void AutoReStartSimulator::close()
{
	m_alasTimer->stop();
	m_SimulatorTimer->stop();

	m_selectPathButton->setEnabled(true);
	m_serialEdit->setEnabled(true);
}

void AutoReStartSimulator::reStart()
{
	// 添加状态检查，避免重复重启
	if (m_alasTimer->isActive() && m_SimulatorTimer->isActive())
	{
		close();			//关闭定时器
		closeAlas();		//关闭Alas
		reStartSimulator();	//重新打开模拟器
		QTimer::singleShot(30000, this, [this]
			{
				openAlas();	//打开Alas
				open();		//打开定时器
			});
	}
}

void AutoReStartSimulator::checkSimulator()
{
	m_SimulatorImage = getSimulatorImage();
	if (sameSimulatorImage())
	{
		reStart();
	}
	m_preSimulatorImage = m_SimulatorImage;
}
void AutoReStartSimulator::reStartSimulator()
{
	GetProcessMessage getProc;
	HWND hwnd = getProc.getProcessHandleByName(processName);
	if (hwnd)
	{
		//获取进程ID
		DWORD processID;
		GetWindowThreadProcessId(hwnd, &processID);
		//发送关闭消息
		::SendMessage(hwnd, WM_CLOSE, 0, 0);
		//等待结束
		waitProcessExit(processID, 5000);
		//重新打开
		openSimulator();
	}
}
bool AutoReStartSimulator::waitProcessExit(DWORD processID, DWORD timeoutMs)
{
	//尝试打开 如果无法打开 那么就假定已经退出
	HANDLE hProcess = OpenProcess(SYNCHRONIZE, FALSE, processID);
	if (hProcess)
	{
		DWORD result = WaitForSingleObject(hProcess, timeoutMs);
		CloseHandle(hProcess);
		return (result == WAIT_OBJECT_0);
	}
	return true;
}
void AutoReStartSimulator::openSimulator()
{
	if (programFilePath.isEmpty() || !QFile::exists(programFilePath))
	{
		QMessageBox::warning(this, "错误", "模拟器路径不存在，请重新选择路径");
		return;
	}

	QProcess::startDetached(programFilePath);
}
bool AutoReStartSimulator::sameSimulatorImage()
{
	//这里需要两张图片完全相等 主要是为了防止模拟器卡死
	return m_preSimulatorImage == m_SimulatorImage && !m_preSimulatorImage.isNull() && !m_SimulatorImage.isNull();
}
QImage AutoReStartSimulator::getSimulatorImage()
{
	if (serial.isEmpty())
	{
		return QImage();
	}

	QProcess process;
	process.start("./adb.exe",
		QStringList() << "-s" << serial << "exec-out" << "screencap" << "-p");

	if (process.waitForFinished(10000))
	{
		QByteArray imageData = process.readAllStandardOutput();
		QImage image;
		if (image.loadFromData(imageData, "PNG"))
		{
			return image;
		}
	}

	return QImage();
}

void AutoReStartSimulator::checkAlas()
{
	//如果alas没有打开 那么重启模拟器
	if (!isOpenAlas())
	{
		reStart();
	}
}
void AutoReStartSimulator::openAlas()
{
	if (!isOpenAlas())
	{
		HWND hwnd = ::FindWindow(L"Chrome_WidgetWin_1", L"Alas");
		if (hwnd)
			clickedAlas(hwnd, 800, 138);
	}
}
void AutoReStartSimulator::closeAlas()
{
	if (isOpenAlas())
	{
		HWND hwnd = ::FindWindow(L"Chrome_WidgetWin_1", L"Alas");
		if (hwnd)
			clickedAlas(hwnd, 800, 138);
	}
}
void AutoReStartSimulator::clickedAlas(HWND hwnd, int x, int y)
{
	//获取窗口客户区坐标
	RECT clientRect;
	GetClientRect(hwnd, &clientRect);

	//转换坐标
	POINT clientPoint = { x,y };
	ClientToScreen(hwnd, &clientPoint);

	//将坐标转换为lParam
	LPARAM lParam = MAKELPARAM(x, y);
	::PostMessage(hwnd, WM_MOUSEMOVE, 0, lParam);
	::PostMessage(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, lParam);
	QThread::msleep(50); // 短暂延迟模拟真实点击
	::PostMessage(hwnd, WM_LBUTTONUP, 0, lParam);
}
bool AutoReStartSimulator::checkPostionColorAlas(HWND hwnd, QImage alas, int x, int y, QColor color)
{
	QColor cr = QColor(alas.pixel(x, y));
	if (cr != color)
	{
		clickedAlas(hwnd, x, y);
		return false;
	}
	return true;
}
bool AutoReStartSimulator::isOpenAlas()
{
	HWND hwnd = ::FindWindow(L"Chrome_WidgetWin_1", L"Alas");
	if (hwnd)
	{
		int x, y;
		WindowSnapshot snapshot;
		snapshot.setWindowModel(WindowSnapshot::WindowModel::CombinationWindow);
		snapshot.setHandleMinimizedWindows(true);		//处理最小化窗口
		snapshot.setMinimizedWindowPosition(false);		//最小化窗口处理以后放置位置
		snapshot.setSize(1920, 1320);

		//判断alas是否在alas页面
		QImage alas = snapshot.captureWindow(hwnd);
		x = 8, y = 212;
		checkPostionColorAlas(hwnd, alas, x, y, QColor(78, 76, 151));

		//判断alas是否在主页
		alas = snapshot.captureWindow(hwnd);
		x = 122, y = 134;
		checkPostionColorAlas(hwnd, alas, x, y, QColor(78, 76, 151));

		//判断alas是否打开
		alas = snapshot.captureWindow(hwnd);
		x = 800, y = 138;
		return checkPostionColorAlas(hwnd, alas, x, y, QColor(255, 255, 255));
	}
	return false;
}

void AutoReStartSimulator::selectSimulatorPath()
{
	QString filePath = QFileDialog::getOpenFileName(this,
		"选择模拟器执行文件",
		"D:\\",
		"Executable Files (*.exe);;All Files (*.*)");

	if (!filePath.isEmpty())
	{
		m_pathEdit->setText(filePath);
		programFilePath = filePath;
		QString exeName = getExeNameFromPath(filePath);
#ifdef UNICODE
		// Unicode版本
		std::wstring wideName = exeName.toStdWString();
		wcscpy_s(processName, MAX_PATH, wideName.c_str());
#else
		// ANSI版本
		std::string ansiName = exeName.toStdString();
		strcpy_s(processName, MAX_PATH, ansiName.c_str());
#endif
		saveSettings(); // 保存设置
	}
}
void AutoReStartSimulator::onSerialTextChanged(const QString& text)
{
	serial = text.trimmed();
	saveSettings();
}

void AutoReStartSimulator::saveSettings()
{
	QSettings settings("AutoReStartSimulator", "AutoReStartSimulator");
	settings.setValue("SimulatorPath", programFilePath);
	settings.setValue("Serial", serial);
}
void AutoReStartSimulator::loadSettings()
{
	QSettings settings("AutoReStartSimulator", "AutoReStartSimulator");
	programFilePath = settings.value("SimulatorPath").toString();
	serial = settings.value("Serial").toString();
	if (!programFilePath.isEmpty())
	{
		QString exeName = getExeNameFromPath(programFilePath);
#ifdef UNICODE
		std::wstring wideName = exeName.toStdWString();
		wcscpy_s(processName, MAX_PATH, wideName.c_str());
#else
		std::string ansiName = exeName.toStdString();
		strcpy_s(processName, MAX_PATH, ansiName.c_str());
#endif
	}

	m_pathEdit->setText(programFilePath);
	m_serialEdit->setText(serial);
}

QString AutoReStartSimulator::getExeNameFromPath(const QString& path)
{
	QFileInfo fileInfo(path);
	return fileInfo.fileName();
}

void AutoReStartSimulator::test()
{
	//getSimulatorImage();

	//reStartSimulator();	//重新打开模拟器
}
