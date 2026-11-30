#include "widget.h"
#include <QDebug>
#include <QScreen>

// 旧版热区设置把“快速黑屏”写死成 xset（只有 X11 生效），这里在读取配置时
// 统一迁移到 close_screen：它会按当前会话选择 Wayland 下的 DPMS 关闭方式，
// X11 下回退到 xset。迁移结果会写回配置，避免每次启动都再转换一遍。
static QString migrateLegacyScreenOff(const QString &shell)
{
    if (shell.contains(QLatin1String("xset dpms force off"))) {
        return QStringLiteral("sh -c \"sleep 0.5 && /usr/libexec/gxde-requ/bin/close_screen\"");
    }

    return shell;
}

Widget::Widget(QScreen *screen, QWidget *parent) : QWidget(parent) {
    TopLeft = new requ(screen, requ::TopLeft);
    TopRight = new requ(screen, requ::TopRight);
    LowerLeft = new requ(screen, requ::LowerLeft);
    LowerRight = new requ(screen, requ::LowerRight);

    qaq = new QSettings(QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                                + "/.config/GXDE/gxde-requ/gxde-requ-setting.qaq",
                        QSettings::IniFormat);
    QString kwinrules;
    QFileInfo file1(QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                    + "/.config/ukui-kwinrulesrc");
    qDebug() << file1.exists();
    if (file1.exists() == false) {
        kwinrules = "deepin-kwinrulesrc";
    } else {
        kwinrules = "ukui-kwinrulesrc";
    }

    QFile file(QStandardPaths::writableLocation(QStandardPaths::HomeLocation) + "/.config/"
               + kwinrules);
    file.open(QFile::ReadOnly);
    QString r = QLatin1String(file.readAll());
    file.close();

    QSettings tmp(QStandardPaths::writableLocation(QStandardPaths::HomeLocation) + "/.config/"
                          + kwinrules,
                  QSettings::IniFormat);
    qDebug() << r;
    if (!r.contains("gxde-requ", Qt::CaseSensitive)) {
        QSettings *tmp =
                new QSettings(QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                                      + "/.config/" + kwinrules,
                              QSettings::IniFormat);
        tmp->setValue(QString::number(tmp->value("count").toInt() + 1) + "/Description",
                      "gxde-requ");
        tmp->setValue(QString::number(tmp->value("count").toInt() + 1) + "/desktop", -1);
        tmp->setValue(QString::number(tmp->value("count").toInt() + 1) + "/desktoprule", 2);
        tmp->setValue(QString::number(tmp->value("count").toInt() + 1) + "/wmclass",
                      "gxde-requ gxde-requ");
        tmp->setValue(QString::number(tmp->value("count").toInt() + 1) + "/wmclasscomplete", true);
        tmp->setValue(QString::number(tmp->value("count").toInt() + 1) + "/wmclassmatch", 1);
        tmp->setValue("count", tmp->value("count").toInt() + 1);
    }

    auto loadCorner = [&](requ *zone, const QString &key) {
        const QString stored = qaq->value(key).toString();
        const QString migrated = migrateLegacyScreenOff(stored);

        if (migrated != stored) {
            qaq->setValue(key, migrated);
        }

        zone->setShell(migrated);
    };

    loadCorner(TopLeft, "TopLeftShell");
    loadCorner(TopRight, "TopRightShell");
    loadCorner(LowerLeft, "LowerLeftShell");
    loadCorner(LowerRight, "LowerRightShell");

    qDebug() << qaq->value("TopLeftShell").toString();
    qDebug() << qaq->value("TopRightShell").toString();
    qDebug() << qaq->value("LowerLeftShell").toString();
    qDebug() << qaq->value("LowerRightShell").toString();

    // TopLeft->setGeometry(0, 0, 1, 1);
    // TopRight->setGeometry(screenRect.width() - WIDGET_WIDTH, 0, 1, 1);
    // LowerLeft->setGeometry(0, screenRect.height() - WIDGET_WIDTH, 1, 1);
    /*LowerRight->setGeometry(screenRect.width() - WIDGET_WIDTH,
                            screenRect.height() - WIDGET_WIDTH,
                            1,
                            1);*/
}

Widget::~Widget() {
    delete TopLeft;
    delete TopRight;
    delete LowerLeft;
    delete LowerRight;
}
