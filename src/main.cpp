#include "src/widget/widget.h"

#include <DApplication>
#include <DApplicationHelper>
#include <QList>

QList<Widget *> list;

void loadWidget() {
    qDeleteAll(list);
    list.clear();
    for (QScreen *screen : QGuiApplication::screens()) {
        list << new Widget(screen);
    }
}

int main(int argc, char *argv[]) {
    Dtk::Widget::DApplication a(argc, argv);

    if (!a.setSingleInstance("gxde-requ")) {
        return 0;
    }

    loadWidget();

    // 原来的写法把 NULL 当作 receiver 传给四参数 connect，Qt 会直接拒绝该连接，
    // 导致插拔显示器 / 切换主屏后不会为新屏幕重建热区窗口。
    const auto reloadForScreen = [](QScreen *) { loadWidget(); };
    QObject::connect(&a, &QApplication::screenAdded, &a, reloadForScreen);
    QObject::connect(&a, &QApplication::screenRemoved, &a, reloadForScreen);
    QObject::connect(&a, &QApplication::primaryScreenChanged, &a, reloadForScreen);

    return a.exec();
}
