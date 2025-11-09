#include "AutoReStartSimulator.h"
#include <QtWidgets/QApplication>

#ifdef _DEBUG
#pragma comment(linker,"/subsystem:console /entry:mainCRTStartup")
#else
#pragma comment(linker,"/subsystem:windows /entry:mainCRTStartup" )
#endif // DEBUG

int main(int argc, char* argv[])
{
	QApplication app(argc, argv);

	AutoReStartSimulator window;
	window.show();
	return app.exec();
}