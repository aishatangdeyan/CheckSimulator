#pragma once

#include "GetProcessMessage.h"

#include <QtWidgets/QWidget>

#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QLineEdit>

class AutoReStartSimulator : public QWidget
{
	Q_OBJECT

public:
	AutoReStartSimulator(QWidget* parent = nullptr);
	~AutoReStartSimulator();

	void Connection();

	void open();
	void close();

	void reStart();

	//重启模拟器
	void checkSimulator();			//检测模拟器的状态
	void reStartSimulator();		//重启模拟器
	bool waitProcessExit(DWORD processID, DWORD timeoutMs);		//等待进程结束
	void openSimulator();			//打开模拟器
	bool sameSimulatorImage();		//判断两张模拟器是否相同 如果相同 返回true
	QImage getSimulatorImage();		//获取模拟器图片

	//读取alas
	void checkAlas();	//检测alas的状态
	void openAlas();	//打开alas
	void closeAlas();	//关闭alas
	void clickedAlas(HWND hwnd, int x, int y);	//点击alas
	bool checkPostionColorAlas(HWND hwnd, QImage alas, int x, int y, QColor color);	//判断alas某个位置颜色 并点击
	bool isOpenAlas();	//是否打开alas

	//设置
	void selectSimulatorPath();		// 选择模拟器路径
	void saveSettings();			// 保存设置
	void loadSettings();			// 加载设置

	QString getExeNameFromPath(const QString& path); // 从路径获取exe文件名

	void test();

private slots:
	void onSerialTextChanged(const QString& text);	// 串口文本改变

private:
	QLabel* m_countdownAlasLabel;
	QLabel* m_countdownSimulatorLabel;
	QPushButton* m_openButton;
	QPushButton* m_closeButton;

	QPushButton* m_selectPathButton;
	QLineEdit* m_pathEdit;
	QLineEdit* m_serialEdit;
	QLabel* m_serialLabel;

	QString programFilePath;		//模拟器进程路径
	TCHAR processName[MAX_PATH];	//模拟器进程名字
	QString serial;					//模拟器串口

	QImage m_preSimulatorImage;
	QImage m_SimulatorImage;

	QTimer* m_alasTimer;
	QTimer* m_SimulatorTimer;
};

