// Menu do RetroArch: janela Qt6 para controlar o RetroArch do flatpak.
//
//   retroarch-menu                 abre o menu (se já houver um aberto, ele é trocado por este)
//   retroarch-menu --alternar      abre o menu, ou fecha se já estiver aberto (para o atalho global)
//   retroarch-menu --atalho TECLAS define o atalho global do --alternar (ex.: "Meta+Alt+R"; "" remove)
//   (em inglês: --toggle e --shortcut)

#include "traducao.h"
#include "atalho.h"
#include "janela.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTextStream>
#include <QTimer>

#include <unistd.h>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("retroarch-menu"));
    QApplication::setOrganizationName(QStringLiteral("retroarch-menu"));
    QApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QApplication::setDesktopFileName(QStringLiteral("io.github.alexandreafz.retroarchmenu"));

    QCommandLineParser p;
    p.setApplicationDescription(T("Menu externo para o RetroArch: jogos, saves, filtros, controles, núcleos e netplay."));
    // cada opção vale em português e em inglês; a ajuda mostra primeiro a do idioma da interface
    auto nomes = [](const char *pt, const char *en) {
        return Traducao::ingles() ? QStringList{QString::fromLatin1(en), QString::fromLatin1(pt)}
                                  : QStringList{QString::fromLatin1(pt), QString::fromLatin1(en)};
    };
    p.addHelpOption();
    p.addVersionOption();
    p.addOption({nomes("alternar", "toggle"), T("Abre o menu, ou fecha se já estiver aberto.")});
    p.addOption({nomes("atalho", "shortcut"), T("Define o atalho global do --alternar (ex.: \"Meta+Alt+R\"; \"\" remove)."),
                 T("teclas")});
    p.process(app);

    if (p.isSet(QStringLiteral("atalho"))) {
        const QString erro = Atalho::definir(QKeySequence(p.value(QStringLiteral("atalho"))));
        QTextStream(erro.isEmpty() ? stdout : stderr) << (erro.isEmpty() ? T("Atalho definido.") : erro) << '\n';
        return erro.isEmpty() ? 0 : 1;
    }

    // Uma janela só: a nova fecha a antiga (assim ela aparece na frente, até sobre o jogo em tela cheia).
    // O modo de captura (testes) não mexe na janela que estiver aberta.
    const QString captura = qEnvironmentVariable("RETROARCH_MENU_CAPTURA");
    const QString nome = QStringLiteral("retroarch-menu-%1").arg(getuid());
    QLocalSocket outra;
    if (captura.isEmpty()) outra.connectToServer(nome);
    if (captura.isEmpty() && outra.waitForConnected(300)) {
        outra.write("sair");
        outra.waitForBytesWritten(300);
        outra.waitForDisconnected(1000);
        if (p.isSet(QStringLiteral("alternar"))) return 0;
    }
    QLocalServer servidor;
    if (captura.isEmpty()) {
        QLocalServer::removeServer(nome);
        servidor.listen(nome);
    }
    QObject::connect(&servidor, &QLocalServer::newConnection, &app, &QApplication::quit);

    Janela j;
    j.show();
    if (!captura.isEmpty()) {
        QTimer::singleShot(500, &j, [&] {
            j.capturar(captura);
            app.quit();
        });
    }
    return app.exec();
}
