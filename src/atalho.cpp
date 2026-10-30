#include "atalho.h"

#include <QDBusInterface>
#include <QDBusReply>
#include <QStandardPaths>
#include <QStringList>

const QString Atalho::ARQUIVO_DESKTOP = QStringLiteral("io.github.alexandreafz.retroarchmenu.desktop");

namespace {

const QString ACAO = QStringLiteral("Alternar");

/** {componente, ação, nome do componente, nome da ação}, como o KGlobalAccel espera. */
QStringList idAcao() {
    return {Atalho::ARQUIVO_DESKTOP, ACAO, QStringLiteral("Menu do RetroArch"), QStringLiteral("Abrir/fechar o menu")};
}

QDBusInterface servico() {
    return QDBusInterface(QStringLiteral("org.kde.kglobalaccel"), QStringLiteral("/kglobalaccel"),
                          QStringLiteral("org.kde.KGlobalAccel"));
}

} // namespace

bool Atalho::desktopInstalado() {
    return !QStandardPaths::locate(QStandardPaths::ApplicationsLocation, ARQUIVO_DESKTOP).isEmpty();
}

QKeySequence Atalho::atual() {
    QDBusInterface s = servico();
    if (!s.isValid()) return {};
    QDBusReply<QList<int>> r = s.call(QStringLiteral("shortcut"), idAcao());
    if (!r.isValid() || r.value().isEmpty()) return {};
    return QKeySequence(r.value().first());
}

QString Atalho::definir(const QKeySequence &teclas) {
    QDBusInterface s = servico();
    if (!s.isValid()) return QStringLiteral("O serviço de atalhos do Plasma (kglobalaccel) não está disponível.");
    if (!desktopInstalado())
        return QStringLiteral("O arquivo %1 não está instalado. "
                              "Instale o pacote .deb do menu.").arg(ARQUIVO_DESKTOP);
    QList<int> keys;
    if (!teclas.isEmpty()) {
        int k = teclas[0].toCombined();
        QDBusReply<bool> livre = s.call(QStringLiteral("isGlobalShortcutAvailable"), k, ARQUIVO_DESKTOP);
        if (livre.isValid() && !livre.value()) {
            QDBusReply<QStringList> dono = s.call(QStringLiteral("action"), k);
            QString quem = dono.isValid() && dono.value().size() >= 4
                ? QStringLiteral("“%1” (%2)").arg(dono.value()[3], dono.value()[2])
                : QStringLiteral("outra ação");
            return QStringLiteral("%1 já é usado por %2.").arg(teclas.toString(QKeySequence::NativeText), quem);
        }
        keys << k;
    }
    s.call(QStringLiteral("doRegister"), idAcao());
    QDBusMessage r = s.call(QStringLiteral("setForeignShortcut"), idAcao(), QVariant::fromValue(keys));
    if (r.type() == QDBusMessage::ErrorMessage) return r.errorMessage();
    if (atual() != (teclas.isEmpty() ? QKeySequence() : QKeySequence(teclas[0])))
        return QStringLiteral("O Plasma não aceitou o atalho.");
    return {};
}
