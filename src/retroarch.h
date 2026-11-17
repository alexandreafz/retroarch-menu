#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

/**
 * Tudo o que o menu sabe sobre o RetroArch do flatpak (org.libretro.RetroArch):
 * onde ficam as coisas, como ler/gravar a configuração e como mandar comandos
 * pela porta UDP 55355 ("network commands").
 */

/** Arquivo de configuração no formato do RetroArch: chave = "valor". O resto do arquivo é preservado. */
class Cfg {
public:
    explicit Cfg(QString caminho = {});
    bool carregar();
    bool salvar();
    bool tem(const QString &chave) const { return m_indice.contains(chave); }
    QString valor(const QString &chave, const QString &padrao = {}) const;
    void definir(const QString &chave, const QString &valor);
    void remover(const QString &chave);
    QStringList chaves() const { return m_indice.keys(); }
    bool alterado() const { return m_alterado; }
    QString caminho() const { return m_caminho; }

private:
    QString m_caminho;
    QStringList m_linhas;
    QHash<QString, int> m_indice;
    bool m_alterado = false;
};

/** Um core instalado: o .so e o que diz o .info correspondente. */
struct Core {
    QString arquivo;       // caminho do .so (no host; dentro do flatpak é o mesmo)
    QString nome;          // corename: é o nome da pasta dos saves ("Genesis Plus GX")
    QString exibicao;      // display_name
    QStringList extensoes;
};

/** Resposta do GET_STATUS. */
struct Status {
    enum Tipo { Fechado, SemComandos, SemJogo, Jogando, Pausado };
    Tipo tipo = Fechado;
    QString sistema;   // ex.: "mega_drive"
    QString jogo;      // nome do arquivo sem extensão
    bool temJogo() const { return tipo == Jogando || tipo == Pausado; }
};

/** Item do histórico do RetroArch (content_history.lpl). */
struct ItemHistorico {
    QString jogo;
    QString core;      // caminho do .so
    QString nomeCore;  // display_name gravado no histórico
};

namespace Ra {

/** RetroArch do flatpak ou do sistema (comando retroarch, ex.: o do Debian); escolha em Opções. */
bool usaFlatpak();
bool flatpakInstalado();
bool sistemaInstalado();
QString pastaConfigPadrao(bool flatpak);   // ~/.var/app/org.libretro.RetroArch/config/retroarch ou ~/.config/retroarch
QString pastaConfig();          // a escolhida em Opções, ou a padrão
QString arquivoCfg();           // .../retroarch.cfg
QString arquivoExtra();         // .../retroarch-menu.cfg (passado com --appendconfig)
bool instalado();
QString paraHost(QString caminho);           // "~/..." e "/app/..." -> caminho real no host
QString paraFlatpak(const QString &host);    // caminho do host -> como o RetroArch o vê

/** Valor efetivo: retroarch-menu.cfg tem prioridade sobre retroarch.cfg. */
QString valor(const QString &chave, const QString &padrao = {});
/**
 * Grava no retroarch-menu.cfg (vale sempre que o jogo é aberto pelo menu) e, se o
 * RetroArch estiver fechado, também no retroarch.cfg (com cópia .AAAAMMDDHHMMSS.bak antes; ficam as 5 últimas).
 */
void definir(const QHash<QString, QString> &valores);
/** Ações (chaves input_…) que usam esta tecla; só conta o que é tecla de verdade (tem um _btn ao lado). */
QStringList usosDaTecla(const QString &tecla);
/**
 * Ações que já usam este botão do controle (chaves input_…_btn com esse valor) e que valem junto com
 * "chave" (input_playerN_x ou input_atalho): as do mesmo jogador e os atalhos gerais. Sem o "_btn".
 */
QStringList usosDoBotao(const QString &botao, const QString &chave);
/**
 * Perfil do controle (autoconfiguração do RetroArch), gravado em pastaPerfis()/udev.
 * Como o RetroArch só lê uma pasta de perfis, ela recebe atalhos (symlinks) para os perfis prontos
 * dele e joypad_autoconfig_dir passa a apontar para ela. "binds": "b_btn" -> "0", "l2_axis" -> "+5"…
 * Devolve o arquivo gravado, ou "" (e o motivo em *erro).
 */
/** ~/.config/retroarch-menu/autoconfig: perfis do menu + atalhos para os perfis do RetroArch. */
QString pastaPerfis();
QString salvarPerfilControle(const QString &nome, int vendor, int produto, const QHash<QString, QString> &binds,
                             QString *erro = nullptr);
/** O perfil que o RetroArch usa para o controle ("input_b_btn" -> "0"…), ou vazio se não houver. */
QHash<QString, QString> bindsDoControle(const QString &nome, int vendor, int produto);
/**
 * Perfis do teclado: todas as teclas (jogadores e atalhos) num arquivo com nome,
 * em ~/.config/retroarch-menu/teclado/<nome>.cfg. Restaurar aplica com definir().
 */
QString pastaPerfisTeclado();
QStringList perfisTeclado();
QString salvarPerfilTeclado(const QString &nome, QString *erro = nullptr);   // devolve o arquivo, ou ""
bool restaurarPerfilTeclado(const QString &nome, QString *erro = nullptr);
bool excluirPerfilTeclado(const QString &nome, QString *erro = nullptr);
bool renomearPerfilTeclado(const QString &antigo, const QString &novo, QString *erro = nullptr);

/**
 * Controle de 6 botões do Mega Drive para o jogador (1 ou 2), nos núcleos Genesis Plus GX
 * (e Wide), pelo tipo de dispositivo no remapeamento do núcleo (config/remaps/<núcleo>/<núcleo>.rmp),
 * e PicoDrive, pela opção picodrive_inputN. Desligado: Genesis Plus GX volta ao automático
 * (6 botões só nos jogos que declaram) e PicoDrive a 3 botões.
 */
bool seisBotoesMegaDrive(int jogador);
bool definirSeisBotoesMegaDrive(int jogador, bool ligado, QString *erro = nullptr);

/**
 * Pistola do Saturn (núcleo Beetle Saturn), por jogo: o tipo de dispositivo do jogador 1 fica no
 * remapeamento do jogo (config/remaps/Beetle Saturn/<nome do jogo>.rmp), então os outros jogos
 * continuam com o controle. nomeJogo = nome do arquivo do jogo sem a extensão.
 */
constexpr int VIRTUA_GUN = 260;   // RETRO_DEVICE_SUBCLASS(LIGHTGUN, 0): pistola japonesa
constexpr int STUNNER = 516;      // RETRO_DEVICE_SUBCLASS(LIGHTGUN, 1): pistola americana
const QString NUCLEO_SATURN = QStringLiteral("Beetle Saturn");
/** Jogos com pistola: nome do jogo -> VIRTUA_GUN ou STUNNER. */
QHash<QString, int> jogosComPistolaSaturn();
/** dispositivo 0 desliga (volta ao controle). */
bool definirPistolaSaturn(const QString &nomeJogo, int dispositivo, QString *erro = nullptr);

/** Opção de núcleo (config/<núcleo>/<núcleo>.opt). */
QString opcaoNucleo(const QString &nucleo, const QString &chave, const QString &padrao = {});
bool definirOpcaoNucleo(const QString &nucleo, const QString &chave, const QString &valor, QString *erro = nullptr);

/**
 * Cópias com nome do perfil do controle, em ~/.config/retroarch-menu/controle/<nome>.cfg.
 * Restaurar devolve a cópia ao perfil ativo do controle de que ela é (input_device/vendor/produto).
 */
struct PerfilControle {
    QString nome;
    QString controle;   // input_device
};
QString pastaPerfisControle();
QList<PerfilControle> perfisControle();
bool guardarPerfilControle(const QString &nome, const QString &arquivoAtivo, QString *erro = nullptr);
QString restaurarPerfilControle(const QString &nome, QString *erro = nullptr);   // devolve o perfil ativo, ou ""
/** Apaga só a cópia guardada; o perfil ativo do controle continua valendo. */
bool excluirPerfilControle(const QString &nome, QString *erro = nullptr);
bool renomearPerfilControle(const QString &antigo, const QString &novo, QString *erro = nullptr);
/** Conteúdo da cópia guardada ("input_b_btn" -> "0"…), ou vazio. */
QHash<QString, QString> bindsPerfilControle(const QString &nome);

/** Apaga os ajustes guardados pelo menu (só fica o network_cmd_enable). */
void esquecerAjustes();
/**
 * Garante network_cmd_enable = "true" e reaplica no retroarch.cfg tudo o que está no retroarch-menu.cfg
 * (no principal, só com o RetroArch fechado).
 */
void prepararComandos();

bool processoAberto();
Status status();
void comando(const QString &cmd);
QString comandoComResposta(const QString &cmd, int esperaMs = 300);

QList<Core> cores();
Core coreDoArquivo(const QString &so);
QList<ItemHistorico> historico();
/** Tira dos recentes o jogo aberto com aquele core (jogo vazio = apaga todos). */
bool apagarHistorico(const QString &jogo = {}, const QString &core = {});

/**
 * Jogos com a pistola do Saturn abrem pelo X11 (XWayland): no Wayland, o RetroArch 1.22 ignora os botões
 * configurados da pistola (esquerdo atira, meio recarrega e direito é o Start, fixos).
 */
bool precisaX11(const QString &core, const QString &jogo);
/**
 * Abre o RetroArch (com jogo, se core e jogo não forem vazios), sempre com --config da pasta escolhida.
 * extras: mais argumentos, ex.: netplay ("--host", "--connect", "--port"…); "--appendconfig=arquivo"
 * soma mais um arquivo de configuração aos do menu, só nessa abertura.
 */
bool abrir(const QString &core = {}, const QString &jogo = {}, const QStringList &extras = {});
/** Extensão que conta para escolher o núcleo (para .zip, a do primeiro arquivo de dentro). */
QString extensaoDoJogo(const QString &caminho);
/** Fecha o RetroArch (o save automático é feito por ele) e espera o processo sumir. */
bool fechar(int esperaMs = 8000);

// Saves
QString pastaSaves(const Core &core, const QString &jogo);
QString arquivoSlot(const QString &pasta, const QString &nomeJogo, int slot);
/**
 * Salva o jogo aberto no arquivo de slot "destino" (ver arquivoSlot; nunca o automático) e deixa
 * esse slot como o atual do RetroArch (F2/F4 nele passam a usar o mesmo slot).
 * Devolve false se o RetroArch não gravou nada ou se o slot atual não pôde ser conferido.
 */
bool salvarNoSlot(const QString &destino);
/** Deixa o slot do arquivo como o atual do RetroArch e carrega. */
bool carregarSlot(const QString &arquivo);

// Shaders e filtros
QString extensaoShader();           // "glslp" ou "slangp", conforme o driver de vídeo
QStringList pastasShaders();        // pastas no host onde procurar presets
QString shaderAtual();              // caminho no host do preset global, ou ""
/** Grava (ou apaga, se vazio) o preset global e aplica no jogo aberto. */
void definirShader(const QString &presetHost);
QString pastaFiltros();
QString filtroAtual();              // caminho no host do .filt, ou ""

} // namespace Ra
