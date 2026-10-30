#pragma once

#include <QKeySequence>
#include <QString>

/**
 * Atalho global do Plasma (KGlobalAccel, por D-Bus) para a ação "Abrir/fechar o menu"
 * do arquivo .desktop: o Plasma roda "retroarch-menu --alternar" mesmo com o app fechado.
 */
namespace Atalho {
extern const QString ARQUIVO_DESKTOP;

/** O .desktop está instalado (é ele que diz ao Plasma o que rodar)? */
bool desktopInstalado();
/** O atalho definido agora (vazio se não houver ou se o Plasma não responder). */
QKeySequence atual();
/** Define o atalho (vazio = remove). Devolve a mensagem de erro, ou "" se deu certo. */
QString definir(const QKeySequence &teclas);
}
