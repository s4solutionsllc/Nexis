#include "nexis_application.h"

#include <QEvent>

bool NexisApplication::isQuitting()
{
    const auto *app = qobject_cast<NexisApplication *>(QCoreApplication::instance());
    return app && app->mQuitting;
}

bool NexisApplication::event(QEvent *event)
{
    if (event->type() != QEvent::Quit)
        return QApplication::event(event);

    // Restore rather than reset, so a nested quit cannot clear the outer flag.
    const bool wasQuitting = mQuitting;
    mQuitting = true;
    const bool handled = QApplication::event(event);
    if (!event->isAccepted())
        mQuitting = wasQuitting;
    return handled;
}
