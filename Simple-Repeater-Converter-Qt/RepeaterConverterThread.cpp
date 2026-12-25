#include "RepeaterConverterThread.h"
#include <QCoreApplication>
#include <QSettings>

RepeaterConverterThread::RepeaterConverterThread(QObject *parent)
    : QObject(parent)
{
    QSettings iniFile(QCoreApplication::applicationDirPath() + "/" +
                      QCoreApplication::applicationName() + ".ini", QSettings::IniFormat);
    repeaterConverter = new RepeaterConverter(iniFile.value("RepeaterConverter/Port", 7).toInt(),
                                              iniFile.value("RepeaterConverter/Address", 1).toInt());
    repeaterConverter->moveToThread(&repeaterConverterThread);

    connect(&repeaterConverterThread, &QThread::finished, repeaterConverter, &QObject::deleteLater);
    connect(&repeaterConverterThread, &QThread::started, repeaterConverter, &RepeaterConverter::connectDAModule);
    connect(this, &RepeaterConverterThread::setPortAddress, repeaterConverter, &RepeaterConverter::setPortAddress);
    connect(this, &RepeaterConverterThread::setNewAddress, repeaterConverter, &RepeaterConverter::setNewAddress);
    connect(this, &RepeaterConverterThread::setInterfaces, repeaterConverter, &RepeaterConverter::setInterfaces, Qt::QueuedConnection);
    connect(this, &RepeaterConverterThread::setRs232, repeaterConverter, &RepeaterConverter::setRs232, Qt::QueuedConnection);
    connect(this, &RepeaterConverterThread::setRs485, repeaterConverter, &RepeaterConverter::setRs485, Qt::QueuedConnection);
    connect(this, &RepeaterConverterThread::setSettings, repeaterConverter, &RepeaterConverter::setSettings, Qt::QueuedConnection);
    connect(this, &RepeaterConverterThread::saveSettings, repeaterConverter, &RepeaterConverter::saveSettings);
    repeaterConverterThread.start();
}

RepeaterConverterThread::~RepeaterConverterThread()
{
    repeaterConverterThread.quit();
    repeaterConverterThread.wait();
}

void RepeaterConverterThread::getSafeData(RepeaterConverter::State &outState) const
{
    repeaterConverter->getSafeData(outState);
}
