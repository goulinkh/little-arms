#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QWindow>

#include <optional>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

// Desktop notifications over org.freedesktop.Notifications (D-Bus), answered
// by GNOME Shell, KDE, mako, swaync, dunst, and other freedesktop daemons.
// Clicking a notification's default action emits `activated` with its target
// pane and any xdg-activation token the server sent so the window can raise.
//
// Terminals hand OSC 9 / OSC 777 notifications here from the network
// thread; they reach QML as `terminalNotified` on the GUI thread.
//
// A tab has at most one notification up: a new one replaces it on screen.
class Notifier : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // Session D-Bus is reachable. Without it nothing can be sent.
    Q_PROPERTY(bool available READ available CONSTANT)

public:
    explicit Notifier(QObject *parent = nullptr);
    ~Notifier() override;
    static Notifier *instance();
    static Notifier *create(QQmlEngine *, QJSEngine *);

    bool available() const;
    Q_INVOKABLE void send(const QString &title, const QString &body, const QString &sessionId,
                          const QString &windowId, const QString &blockId = QString());
    // Raise and focus `window`, passing any Wayland xdg-activation token to
    // Qt's xdg-shell plugin before requestActivate().
    Q_INVOKABLE void activateWindow(QWindow *window, const QString &token);
    // Play a short freedesktop alert sound for program activity (blocked/error/done).
    Q_INVOKABLE void playSound(const QString &kind, qreal volume);
    // Installed fonts from Qt's font database (for Settings > Terminal > Typography).
    Q_INVOKABLE QStringList fontFamilies(bool monoOnly) const;
    Q_INVOKABLE QStringList fontStyles(const QString &family) const;

    // Any thread.
    static void terminalNotification(const QString &blockId, const QString &title, const QString &body);

signals:
    void activated(const QString &sessionId, const QString &windowId, const QString &blockId,
                   const QString &activationToken);
    void terminalNotified(const QString &blockId, const QString &title, const QString &body);

private slots:
    void onActivationToken(uint id, const QString &token);
    void onActionInvoked(uint id, const QString &actionKey);
    void onNotificationClosed(uint id, uint reason);

private:
    struct Queued {
        QString title, body, sessionId, windowId, blockId;
    };
    struct Slot {
        uint id = 0; // notification id from the server, for replacing it
        bool inFlight = false;
        // A newer notification for the tab, held until `id` arrives so it
        // can replace this one instead of showing beside it.
        std::optional<Queued> next;
    };
    struct Pending {
        QString key;
        QString sessionId;
        QString windowId;
        QString blockId;
        QString activationToken;
    };

    void queryCapabilities();

    bool m_available = false;
    bool m_capsKnown = false;
    bool m_capsQueryInFlight = false;
    bool m_supportsActions = true;
    QHash<QString, Slot> m_slots;   // by tab
    QHash<uint, Pending> m_pending; // by notification id
    QList<uint> m_order;            // notification ids, oldest first
};
