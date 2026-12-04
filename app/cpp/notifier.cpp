#include "notifier.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QMetaObject>
#include <QProcess>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <mutex>
#include <utility>

namespace {
constexpr auto kNotifyService = "org.freedesktop.Notifications";
constexpr auto kNotifyPath = "/org/freedesktop/Notifications";
constexpr auto kNotifyInterface = "org.freedesktop.Notifications";

// Terminal callbacks on the network thread post to the notifier. The mutex
// spans the post and the destructor's reset, so a post never reaches a
// notifier that's being destroyed (Qt drops events still queued for it).
std::mutex g_mutex;
Notifier *g_notifier = nullptr;
}

Notifier::Notifier(QObject *parent) : QObject(parent)
{
    {
        // However QML makes the singleton, terminals reach this one.
        std::lock_guard lock(g_mutex);
        if (!g_notifier)
            g_notifier = this;
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    m_available = bus.isConnected();
    if (m_available) {
        const QString service = QString::fromLatin1(kNotifyService);
        const QString path = QString::fromLatin1(kNotifyPath);
        const QString iface = QString::fromLatin1(kNotifyInterface);
        bus.connect(service, path, iface, QStringLiteral("ActivationToken"), this,
                    SLOT(onActivationToken(uint,QString)));
        bus.connect(service, path, iface, QStringLiteral("ActionInvoked"), this,
                    SLOT(onActionInvoked(uint,QString)));
        bus.connect(service, path, iface, QStringLiteral("NotificationClosed"), this,
                    SLOT(onNotificationClosed(uint,uint)));
        queryCapabilities();
    }
}

Notifier::~Notifier()
{
    std::lock_guard lock(g_mutex);
    if (g_notifier == this)
        g_notifier = nullptr;
}

Notifier *Notifier::instance()
{
    {
        std::lock_guard lock(g_mutex);
        if (g_notifier)
            return g_notifier;
    }
    return new Notifier(QCoreApplication::instance());
}

Notifier *Notifier::create(QQmlEngine *, QJSEngine *)
{
    Notifier *n = instance();
    QQmlEngine::setObjectOwnership(n, QQmlEngine::CppOwnership);
    return n;
}

bool Notifier::available() const
{
    return m_available;
}

void Notifier::queryCapabilities()
{
    if (!m_available || m_capsQueryInFlight)
        return;
    m_capsQueryInFlight = true;
    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kNotifyService),
        QString::fromLatin1(kNotifyPath),
        QString::fromLatin1(kNotifyInterface),
        QStringLiteral("GetCapabilities"));
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher] {
        m_capsQueryInFlight = false;
        QDBusPendingReply<QStringList> reply = *watcher;
        watcher->deleteLater();
        if (!reply.isError()) {
            m_capsKnown = true;
            m_supportsActions = reply.value().contains(QStringLiteral("actions"));
        }
    });
}

void Notifier::send(const QString &title, const QString &body, const QString &sessionId, const QString &windowId,
                    const QString &blockId)
{
    if (!m_available)
        return;
    if (!m_capsKnown)
        queryCapabilities();

    const QString key = (!sessionId.isEmpty() || !windowId.isEmpty())
        ? (sessionId + QLatin1Char('/') + windowId)
        : (!blockId.isEmpty() ? blockId : QStringLiteral("system"));

    // Replace this tab's notification instead of stacking another. If the
    // previous Notify call hasn't returned its id yet, hold the newest until
    // it does so it can replace in place.
    Slot &slot = m_slots[key];
    if (slot.inFlight) {
        slot.next = Queued{title, body, sessionId, windowId, blockId};
        return;
    }
    const uint replacesId = slot.id;
    slot.inFlight = true;

    // GNOME Shell uses desktop-entry to attribute the notification to this
    // app and authorize activation.
    QString desktopEntry = QGuiApplication::desktopFileName();
    if (desktopEntry.endsWith(QLatin1String(".desktop")))
        desktopEntry.chop(8);
    if (desktopEntry.isEmpty())
        desktopEntry = QStringLiteral("rex-community");

    QVariantMap hints;
    hints.insert(QStringLiteral("desktop-entry"), desktopEntry);

    QStringList actions;
    if (m_supportsActions)
        actions << QStringLiteral("default") << QStringLiteral("Open");

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QString::fromLatin1(kNotifyService),
        QString::fromLatin1(kNotifyPath),
        QString::fromLatin1(kNotifyInterface),
        QStringLiteral("Notify"));
    // Snapd doesn't add a snap's icons to the host icon theme, so a snap
    // names its icon by path.
    QString icon = QStringLiteral("rex-community");
    if (const QString snap = qEnvironmentVariable("SNAP"); !snap.isEmpty()) {
        const QString path = snap + QStringLiteral("/usr/share/icons/hicolor/512x512/apps/rex-community.png");
        if (QFile::exists(path))
            icon = path;
    }
    msg << QStringLiteral("Rex Community Client")
        << replacesId
        << icon
        << (title.isEmpty() ? QStringLiteral("Rex Community") : title)
        << body
        << actions
        << hints
        << qint32(-1);

    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [this, watcher, key, replacesId, sessionId, windowId, blockId] {
                QDBusPendingReply<uint> reply = *watcher;
                watcher->deleteLater();
                auto slotIt = m_slots.find(key);
                if (slotIt == m_slots.end())
                    return;
                slotIt->inFlight = false;
                if (reply.isError()) {
                    slotIt->next.reset();
                    if (slotIt->id == 0)
                        m_slots.erase(slotIt);
                    return;
                }
                const uint id = reply.value();
                if (id == 0) {
                    slotIt->next.reset();
                    if (slotIt->id == 0)
                        m_slots.erase(slotIt);
                    return;
                }
                if (replacesId != 0 && replacesId != id) {
                    m_pending.remove(replacesId);
                    m_order.removeAll(replacesId);
                }
                slotIt->id = id;
                m_pending.insert(id, Pending{key, sessionId, windowId, blockId, QString()});
                m_order.removeAll(id);
                m_order.append(id);
                constexpr int kMaxTracked = 64;
                while (m_order.size() > kMaxTracked) {
                    const uint oldest = m_order.takeFirst();
                    if (auto pIt = m_pending.find(oldest); pIt != m_pending.end()) {
                        const QString oldKey = pIt->key;
                        m_pending.erase(pIt);
                        if (auto sIt = m_slots.find(oldKey);
                            sIt != m_slots.end() && sIt->id == oldest && !sIt->inFlight)
                            m_slots.erase(sIt);
                    }
                }
                if (slotIt->next) {
                    const Queued next = *slotIt->next;
                    slotIt->next.reset();
                    send(next.title, next.body, next.sessionId, next.windowId, next.blockId);
                }
            });
}

void Notifier::activateWindow(QWindow *window, const QString &token)
{
    if (!window)
        return;
    // On X11 a minimized window stays minimized on raise/requestActivate
    // unless WindowMinimized is cleared; on Wayland the flag isn't kept.
    if (window->windowStates() & Qt::WindowMinimized)
        window->setWindowStates(window->windowStates() & ~Qt::WindowMinimized);
    // Qt's Wayland xdg-shell plugin reads and clears XDG_ACTIVATION_TOKEN
    // inside requestActivate() and passes it to xdg_activation_v1::activate.
    if (!token.isEmpty())
        qputenv("XDG_ACTIVATION_TOKEN", token.toUtf8());
    window->raise();
    window->requestActivate();
    // Clean up on X11 or Wayland compositors without xdg_activation_v1 so
    // the token doesn't linger in the environment.
    if (!token.isEmpty())
        qunsetenv("XDG_ACTIVATION_TOKEN");
}

void Notifier::onActivationToken(uint id, const QString &token)
{
    if (auto it = m_pending.find(id); it != m_pending.end())
        it->activationToken = token;
}

void Notifier::onActionInvoked(uint id, const QString &actionKey)
{
    if (actionKey != QLatin1String("default"))
        return;
    auto it = m_pending.find(id);
    if (it == m_pending.end())
        return;
    const QString sessionId = it->sessionId;
    const QString windowId = it->windowId;
    const QString blockId = it->blockId;
    const QString token = std::exchange(it->activationToken, QString());
    emit activated(sessionId, windowId, blockId, token);
}

void Notifier::onNotificationClosed(uint id, uint)
{
    auto it = m_pending.find(id);
    if (it == m_pending.end())
        return;
    const QString key = it->key;
    m_pending.erase(it);
    m_order.removeAll(id);
    if (auto sIt = m_slots.find(key); sIt != m_slots.end() && sIt->id == id) {
        sIt->id = 0;
        if (!sIt->inFlight && !sIt->next)
            m_slots.erase(sIt);
    }
}

void Notifier::playSound(const QString &kind, qreal volume)
{
    const qreal clamped = std::clamp(volume, 0.0, 1.0);
    if (clamped <= 0.01)
        return;

    QStringList candidates;
    if (kind == QLatin1String("error")) {
        candidates << QStringLiteral("/usr/share/sounds/freedesktop/stereo/dialog-error.oga")
                   << QStringLiteral("/usr/share/sounds/freedesktop/stereo/bell.oga");
    } else if (kind == QLatin1String("blocked")) {
        candidates << QStringLiteral("/usr/share/sounds/freedesktop/stereo/dialog-warning.oga")
                   << QStringLiteral("/usr/share/sounds/freedesktop/stereo/message-new-instant.oga")
                   << QStringLiteral("/usr/share/sounds/freedesktop/stereo/bell.oga");
    } else {
        candidates << QStringLiteral("/usr/share/sounds/freedesktop/stereo/complete.oga")
                   << QStringLiteral("/usr/share/sounds/freedesktop/stereo/message.oga")
                   << QStringLiteral("/usr/share/sounds/freedesktop/stereo/bell.oga");
    }
    QString soundFile;
    for (const QString &p : candidates) {
        if (QFile::exists(p)) {
            soundFile = p;
            break;
        }
    }
    if (soundFile.isEmpty())
        return;

    const QString pwPlay = QStandardPaths::findExecutable(QStringLiteral("pw-play"));
    if (!pwPlay.isEmpty()) {
        QProcess::startDetached(pwPlay, {QStringLiteral("--volume"), QString::number(clamped, 'f', 2), soundFile});
        return;
    }
    const QString paPlay = QStandardPaths::findExecutable(QStringLiteral("paplay"));
    if (!paPlay.isEmpty()) {
        const int paVol = static_cast<int>(std::round(clamped * 65536.0));
        QProcess::startDetached(paPlay, {QStringLiteral("--volume=") + QString::number(paVol), soundFile});
    }
}

QStringList Notifier::fontFamilies(bool monoOnly) const
{
    QStringList out;
    const QStringList all = QFontDatabase::families();
    for (const QString &family : all) {
        if (!monoOnly || QFontDatabase::isFixedPitch(family))
            out.append(family);
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

QStringList Notifier::fontStyles(const QString &family) const
{
    if (family.isEmpty())
        return {QStringLiteral("Regular")};
    QStringList styles = QFontDatabase::styles(family);
    if (styles.isEmpty())
        styles << QStringLiteral("Regular");
    return styles;
}

void Notifier::terminalNotification(const QString &blockId, const QString &title, const QString &body)
{
    // Created by QML on the GUI thread at startup; never create it here.
    std::lock_guard lock(g_mutex);
    Notifier *n = g_notifier;
    if (!n)
        return;
    QMetaObject::invokeMethod(n, [n, blockId, title, body] { emit n->terminalNotified(blockId, title, body); },
                              Qt::QueuedConnection);
}
