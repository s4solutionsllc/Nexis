#ifndef NEXIS_APPLICATION_H
#define NEXIS_APPLICATION_H

#include <QApplication>

// Lets windows tell a quit from a user closing them: Qt delivers both as a
// close event, and any window that refuses one cancels the whole quit.
class NexisApplication : public QApplication
{
    Q_OBJECT

public:
    using QApplication::QApplication;

    static bool isQuitting();

    bool event(QEvent *event) override;

protected:
    bool mQuitting = false; // protected: tests run many quits in one process
};

#endif // NEXIS_APPLICATION_H
