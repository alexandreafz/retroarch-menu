#include "retroarch.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QNetworkDatagram>
#include <QUdpSocket>

#include <climits>

// ---------------------------------------------------------------- Cfg

Cfg::Cfg(QString caminho) : m_caminho(std::move(caminho)) {}

bool Cfg::carregar() {
    m_linhas.clear();
    m_indice.clear();
    m_alterado = false;
    QFile f(m_caminho);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    static const QRegularExpression re(QStringLiteral(R"(^\s*([A-Za-z0-9_]+)\s*=)"));
    m_linhas = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
    if (!m_linhas.isEmpty() && m_linhas.last().isEmpty()) m_linhas.removeLast();
    for (int i = 0; i < m_linhas.size(); ++i) {
        auto m = re.match(m_linhas[i]);
        if (m.hasMatch()) m_indice.insert(m.captured(1), i);
    }
    return true;
}

bool Cfg::salvar() {
    QDir().mkpath(QFileInfo(m_caminho).absolutePath());
    QSaveFile f(m_caminho);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    f.write(m_linhas.join(QLatin1Char('\n')).toUtf8());
    f.write("\n");
    if (!f.commit()) return false;
    m_alterado = false;
    return true;
}

QString Cfg::valor(const QString &chave, const QString &padrao) const {
    auto it = m_indice.constFind(chave);
    if (it == m_indice.constEnd()) return padrao;
    QString v = m_linhas[*it].section(QLatin1Char('='), 1).trimmed();
    if (v.size() >= 2 && v.startsWith(QLatin1Char('"')) && v.endsWith(QLatin1Char('"'))) v = v.mid(1, v.size() - 2);
    return v;
}

void Cfg::definir(const QString &chave, const QString &valor) {
    const QString linha = QStringLiteral("%1 = \"%2\"").arg(chave, valor);
    auto it = m_indice.constFind(chave);
    if (it != m_indice.constEnd()) {
        if (m_linhas[*it] == linha) return;
        m_linhas[*it] = linha;
    } else {
        m_indice.insert(chave, m_linhas.size());
        m_linhas << linha;
    }
    m_alterado = true;
}

void Cfg::remover(const QString &chave) {
    auto it = m_indice.constFind(chave);
    if (it == m_indice.constEnd()) return;
    m_linhas.removeAt(*it);
    m_indice.clear();
    static const QRegularExpression re(QStringLiteral(R"(^\s*([A-Za-z0-9_]+)\s*=)"));
    for (int i = 0; i < m_linhas.size(); ++i) {
        auto m = re.match(m_linhas[i]);
        if (m.hasMatch()) m_indice.insert(m.captured(1), i);
    }
    m_alterado = true;
}

// ---------------------------------------------------------------- Ra

namespace Ra {

namespace {

const quint16 PORTA = 55355;

QString raizApp() {
    static const QString raiz = [] {
        QProcess p;
        p.start(QStringLiteral("flatpak"), {QStringLiteral("info"), QStringLiteral("--show-location"),
                                            QStringLiteral("org.libretro.RetroArch")});
        p.waitForFinished(5000);
        const QString s = QString::fromLocal8Bit(p.readAllStandardOutput()).trimmed();
        return s.isEmpty() ? QString() : s + QStringLiteral("/files");
    }();
    return raiz;
}

Cfg principal() {
    Cfg c(arquivoCfg());
    c.carregar();
    return c;
}

Cfg extra() {
    Cfg c(arquivoExtra());
    c.carregar();
    return c;
}

/** Grava o retroarch.cfg; na primeira gravação de cada execução, guarda uma cópia antes. */
bool salvarPrincipal(Cfg &c) {
    if (!c.alterado()) return true;
    static bool copiaFeita = false;
    if (!copiaFeita) {
        const QString bak = arquivoCfg() + QLatin1Char('.')
            + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMddHHmmss")) + QStringLiteral(".bak");
        copiaFeita = QFile::copy(arquivoCfg(), bak);
        // Guarda só as 5 cópias mais novas (o nome tem a data, então a ordem alfabética é a das datas).
        const QFileInfo cfg(arquivoCfg());
        QStringList baks = cfg.dir().entryList({cfg.fileName() + QStringLiteral(".*.bak")}, QDir::Files, QDir::Name);
        while (baks.size() > 5) QFile::remove(cfg.dir().filePath(baks.takeFirst()));
    }
    return c.salvar();
}

void enviar(QUdpSocket &s, const QString &cmd) {
    s.writeDatagram(cmd.toUtf8(), QHostAddress::LocalHost, PORTA);
}

} // namespace

bool usaFlatpak() {
    const QString v = QSettings().value(QStringLiteral("instalacao")).toString();
    if (v == QLatin1String("flatpak")) return true;
    if (v == QLatin1String("sistema")) return false;
    return !raizApp().isEmpty() || QStandardPaths::findExecutable(QStringLiteral("retroarch")).isEmpty();
}

bool flatpakInstalado() { return !raizApp().isEmpty(); }
bool sistemaInstalado() { return !QStandardPaths::findExecutable(QStringLiteral("retroarch")).isEmpty(); }

QString pastaConfigPadrao(bool flatpak) {
    return QDir::homePath() + (flatpak ? QStringLiteral("/.var/app/org.libretro.RetroArch/config/retroarch")
                                       : QStringLiteral("/.config/retroarch"));
}

QString pastaConfig() {
    const QString p = QSettings().value(QStringLiteral("pastaConfig")).toString();
    return p.isEmpty() ? pastaConfigPadrao(usaFlatpak()) : p;
}
QString arquivoCfg() { return pastaConfig() + QStringLiteral("/retroarch.cfg"); }
QString arquivoExtra() { return pastaConfig() + QStringLiteral("/retroarch-menu.cfg"); }
bool instalado() { return usaFlatpak() ? flatpakInstalado() : sistemaInstalado(); }

QString paraHost(QString c) {
    if (c == QLatin1String("~") || c.startsWith(QLatin1String("~/"))) c = QDir::homePath() + c.mid(1);
    else if (c.startsWith(QLatin1String("/app/")) && usaFlatpak()) c = raizApp() + c.mid(4);
    while (c.size() > 1 && c.endsWith(QLatin1Char('/'))) c.chop(1);
    return c;
}

QString paraFlatpak(const QString &host) {
    if (!usaFlatpak()) return host;
    const QString r = raizApp();
    if (!r.isEmpty() && host.startsWith(r + QLatin1Char('/'))) return QStringLiteral("/app") + host.mid(r.size());
    return host;
}

QString valor(const QString &chave, const QString &padrao) {
    const Cfg e = extra();
    if (e.tem(chave)) return e.valor(chave);
    return principal().valor(chave, padrao);
}

void definir(const QHash<QString, QString> &valores) {
    Cfg e = extra();
    for (auto it = valores.begin(); it != valores.end(); ++it) e.definir(it.key(), it.value());
    e.definir(QStringLiteral("network_cmd_enable"), QStringLiteral("true"));
    if (e.alterado()) e.salvar();
    if (processoAberto()) return;   // ao sair, o RetroArch regrava o retroarch.cfg com o que tem na memória
    Cfg p = principal();
    for (auto it = valores.begin(); it != valores.end(); ++it) p.definir(it.key(), it.value());
    salvarPrincipal(p);
}

QStringList usosDoBotao(const QString &botao, const QString &chave) {
    if (botao.isEmpty() || botao == QLatin1String("nul")) return {};
    static const QRegularExpression jogador(QStringLiteral("^input_player(\\d+)_"));
    const QString meu = jogador.match(chave).captured(1);   // vazio = atalho geral
    const Cfg p = principal(), e = extra();
    QStringList chaves = p.chaves() + e.chaves();
    chaves.removeDuplicates();
    QStringList usos;
    for (const QString &k : std::as_const(chaves)) {
        if (!k.startsWith(QLatin1String("input_")) || !k.endsWith(QLatin1String("_btn"))) continue;
        const QString acao = k.chopped(4);
        if (acao == chave) continue;
        const QString deles = jogador.match(acao).captured(1);
        if (!deles.isEmpty() && !meu.isEmpty() && deles != meu) continue;   // outro jogador, outro controle
        if ((e.tem(k) ? e.valor(k) : p.valor(k)) == botao) usos << acao;
    }
    usos.sort();
    return usos;
}

QStringList usosDaTecla(const QString &tecla) {
    const Cfg p = principal(), e = extra();
    QStringList chaves = p.chaves() + e.chaves();
    chaves.removeDuplicates();
    QStringList usos;
    for (const QString &k : std::as_const(chaves)) {
        if (!k.startsWith(QLatin1String("input_")) || !(p.tem(k + QStringLiteral("_btn")) || e.tem(k + QStringLiteral("_btn"))))
            continue;
        if ((e.tem(k) ? e.valor(k) : p.valor(k)) == tecla) usos << k;
    }
    usos.sort();
    return usos;
}

QString pastaPerfis() {
    // Ao lado do retroarch-menu.conf (~/.config/retroarch-menu).
    return QFileInfo(QSettings().fileName()).absolutePath() + QStringLiteral("/autoconfig");
}

namespace {
/** Pasta de perfis que vem com o RetroArch (caminho como o RetroArch vê e caminho no host). */
QPair<QString, QString> perfisDoRetroArch() {
    QString original = QSettings().value(QStringLiteral("autoconfigOriginal")).toString();
    if (original.isEmpty()) {
        original = valor(QStringLiteral("joypad_autoconfig_dir"));
        if (original.isEmpty() || paraHost(original) == pastaPerfis())
            original = usaFlatpak() ? QStringLiteral("/app/share/libretro/autoconfig")
                                    : QStringLiteral("/usr/share/libretro/autoconfig");
        QSettings().setValue(QStringLiteral("autoconfigOriginal"), original);
    }
    return {original, paraHost(original)};
}
} // namespace

namespace {
/** Põe na nossa pasta os atalhos para os perfis prontos do RetroArch. */
void prepararPastaPerfis() {
    const QString minha = pastaPerfis();
    const auto [origemRa, origemHost] = perfisDoRetroArch();

    // Atalhos para os perfis prontos (os que já existem como arquivo de verdade são nossos: ficam).
    QDirIterator it(origemHost, {QStringLiteral("*.cfg")}, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString rel = QDir(origemHost).relativeFilePath(it.next());
        const QString link = minha + QLatin1Char('/') + rel;
        const QFileInfo fi(link);
        if (fi.exists() || fi.isSymLink()) continue;
        QDir().mkpath(fi.absolutePath());
        QFile::link(origemRa + QLatin1Char('/') + rel, link);
    }
    QDir().mkpath(minha + QStringLiteral("/udev"));
}

/** O perfil ativo do controle: o arquivo que o RetroArch lê. */
QString arquivoPerfilAtivo(const QString &nome, int vendor, int produto) {
    QString base = nome;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9]+")), QStringLiteral("_"));
    return pastaPerfis() + QStringLiteral("/udev/Menu_%1_%2_%3.cfg").arg(base).arg(vendor).arg(produto);
}

QString arquivoPerfilGuardado(const QString &nome) {
    QString base = nome.trimmed();
    base.replace(QRegularExpression(QStringLiteral(R"([/\\:*?"<>|]+)")), QStringLiteral("_"));
    return pastaPerfisControle() + QLatin1Char('/') + base + QStringLiteral(".cfg");
}
} // namespace

QString salvarPerfilControle(const QString &nome, int vendor, int produto, const QHash<QString, QString> &binds,
                             QString *erro) {
    const QString minha = pastaPerfis();
    prepararPastaPerfis();
    const QString arquivo = arquivoPerfilAtivo(nome, vendor, produto);
    Cfg perfil(arquivo);
    perfil.carregar();
    perfil.definir(QStringLiteral("input_driver"), QStringLiteral("udev"));
    perfil.definir(QStringLiteral("input_device"), nome);
    perfil.definir(QStringLiteral("input_device_display_name"), nome);
    perfil.definir(QStringLiteral("input_vendor_id"), QString::number(vendor));
    perfil.definir(QStringLiteral("input_product_id"), QString::number(produto));
    for (auto b = binds.begin(); b != binds.end(); ++b) {
        if (b.value().isEmpty() || b.value() == QLatin1String("nul")) perfil.remover(QStringLiteral("input_") + b.key());
        else perfil.definir(QStringLiteral("input_") + b.key(), b.value());
    }
    if (!perfil.salvar()) {
        if (erro) *erro = QStringLiteral("Não consegui gravar %1.").arg(arquivo);
        return {};
    }
    definir({{QStringLiteral("joypad_autoconfig_dir"), minha}});
    return arquivo;
}

QHash<QString, QString> bindsDoControle(const QString &nome, int vendor, int produto) {
    QString arquivo = arquivoPerfilAtivo(nome, vendor, produto);
    if (!QFileInfo::exists(arquivo)) {
        // O RetroArch escolhe pelo vendor/produto e, sem eles, pelo nome do controle.
        arquivo.clear();
        QString peloNome;
        for (const QString &pasta : {pastaPerfis(), perfisDoRetroArch().second}) {
            QDirIterator it(pasta, {QStringLiteral("*.cfg")}, QDir::Files, QDirIterator::Subdirectories);
            while (it.hasNext() && arquivo.isEmpty()) {
                Cfg c(it.next());
                if (!c.carregar()) continue;
                if (c.valor(QStringLiteral("input_vendor_id")).toInt() == vendor
                    && c.valor(QStringLiteral("input_product_id")).toInt() == produto)
                    arquivo = c.caminho();
                else if (peloNome.isEmpty() && c.valor(QStringLiteral("input_device")) == nome)
                    peloNome = c.caminho();
            }
            if (!arquivo.isEmpty()) break;
        }
        if (arquivo.isEmpty()) arquivo = peloNome;
    }
    QHash<QString, QString> binds;
    Cfg c(arquivo);
    if (arquivo.isEmpty() || !c.carregar()) return binds;
    const QStringList chaves = c.chaves();
    for (const QString &k : chaves) binds[k] = c.valor(k);
    return binds;
}

QString pastaPerfisTeclado() {
    return QFileInfo(QSettings().fileName()).absolutePath() + QStringLiteral("/teclado");
}

QStringList perfisTeclado() {
    QStringList nomes;
    const QStringList arquivos = QDir(pastaPerfisTeclado()).entryList({QStringLiteral("*.cfg")}, QDir::Files, QDir::Name);
    for (const QString &a : arquivos) nomes << QFileInfo(a).completeBaseName();
    return nomes;
}

namespace {
/** Teclas de verdade: chaves input_… que têm um _btn ao lado (como em usosDaTecla). */
QHash<QString, QString> tecladoAtual() {
    const Cfg p = principal(), e = extra();
    QStringList chaves = p.chaves() + e.chaves();
    chaves.removeDuplicates();
    QHash<QString, QString> teclas;
    for (const QString &k : std::as_const(chaves)) {
        if (!k.startsWith(QLatin1String("input_")) || !(p.tem(k + QStringLiteral("_btn")) || e.tem(k + QStringLiteral("_btn"))))
            continue;
        teclas[k] = e.tem(k) ? e.valor(k) : p.valor(k);
    }
    return teclas;
}

QString arquivoPerfilTeclado(const QString &nome) {
    QString base = nome.trimmed();
    base.replace(QRegularExpression(QStringLiteral(R"([/\\:*?"<>|]+)")), QStringLiteral("_"));
    return pastaPerfisTeclado() + QLatin1Char('/') + base + QStringLiteral(".cfg");
}
} // namespace

QString salvarPerfilTeclado(const QString &nome, QString *erro) {
    const QString arquivo = arquivoPerfilTeclado(nome);
    QFile::remove(arquivo);   // o perfil é sempre o teclado inteiro de agora
    Cfg perfil(arquivo);
    const QHash<QString, QString> teclas = tecladoAtual();
    QStringList chaves = teclas.keys();
    chaves.sort();
    for (const QString &k : std::as_const(chaves)) perfil.definir(k, teclas.value(k));
    if (!perfil.salvar()) {
        if (erro) *erro = QStringLiteral("Não consegui gravar %1.").arg(arquivo);
        return {};
    }
    return arquivo;
}

bool excluirPerfilTeclado(const QString &nome, QString *erro) {
    if (QFile::remove(arquivoPerfilTeclado(nome))) return true;
    if (erro) *erro = QStringLiteral("Não consegui apagar %1.").arg(arquivoPerfilTeclado(nome));
    return false;
}

bool restaurarPerfilTeclado(const QString &nome, QString *erro) {
    Cfg perfil(arquivoPerfilTeclado(nome));
    if (!perfil.carregar()) {
        if (erro) *erro = QStringLiteral("Não consegui ler %1.").arg(perfil.caminho());
        return false;
    }
    QHash<QString, QString> v;
    const QStringList chaves = perfil.chaves();
    for (const QString &k : chaves) v[k] = perfil.valor(k);
    definir(v);
    return true;
}

namespace {
const QString DISPOSITIVO_6B = QStringLiteral("513");   // RETRO_DEVICE_SUBCLASS(JOYPAD, 1): "MD Joypad 6 Button"

QString pastaConfigNucleos() {
    const QString d = valor(QStringLiteral("rgui_config_directory"));
    return d.isEmpty() ? pastaConfig() + QStringLiteral("/config") : paraHost(d);
}

QString arquivoDoNucleo(const QString &nucleo, const QString &extensao) {
    return pastaConfigNucleos() + QLatin1Char('/') + nucleo + QLatin1Char('/') + nucleo + extensao;
}

/** Pasta dos remapeamentos de um núcleo (config/remaps/<núcleo>). */
QString pastaRemaps(const QString &nucleo) {
    const QString d = valor(QStringLiteral("input_remapping_directory"));
    const QString pasta = d.isEmpty() ? pastaConfigNucleos() + QStringLiteral("/remaps") : paraHost(d);
    return pasta + QLatin1Char('/') + nucleo;
}

/** Remapeamento do núcleo: é nele que o RetroArch 1.22 lê o tipo de controle (no .cfg do núcleo, não). */
QString remapDoNucleo(const QString &nucleo) {
    return pastaRemaps(nucleo) + QLatin1Char('/') + nucleo + QStringLiteral(".rmp");
}
} // namespace

QHash<QString, int> jogosComPistolaSaturn() {
    QHash<QString, int> jogos;
    const QDir pasta(pastaRemaps(NUCLEO_SATURN));
    const QStringList arquivos = pasta.entryList({QStringLiteral("*.rmp")}, QDir::Files, QDir::Name);
    for (const QString &a : arquivos) {
        const QString nome = a.chopped(4);
        if (nome == NUCLEO_SATURN) continue;   // o do núcleo vale para todos os jogos
        Cfg c(pasta.filePath(a));
        c.carregar();
        const int d = c.valor(QStringLiteral("input_libretro_device_p1")).toInt();
        if (d == VIRTUA_GUN || d == STUNNER) jogos.insert(nome, d);
    }
    return jogos;
}

bool definirPistolaSaturn(const QString &nomeJogo, int dispositivo, QString *erro) {
    Cfg c(pastaRemaps(NUCLEO_SATURN) + QLatin1Char('/') + nomeJogo + QStringLiteral(".rmp"));
    const bool existia = c.carregar();
    const QString chave = QStringLiteral("input_libretro_device_p1");
    if (dispositivo) c.definir(chave, QString::number(dispositivo));
    else c.remover(chave);
    if (!c.alterado()) return true;
    if (c.chaves().isEmpty()) {   // não sobrou nada: sem o arquivo, o jogo volta a usar o do núcleo
        if (existia && !QFile::remove(c.caminho())) {
            if (erro) *erro = QStringLiteral("Não consegui apagar %1.").arg(c.caminho());
            return false;
        }
        return true;
    }
    if (!c.salvar()) {
        if (erro) *erro = QStringLiteral("Não consegui gravar %1.").arg(c.caminho());
        return false;
    }
    return true;
}

QString opcaoNucleo(const QString &nucleo, const QString &chave, const QString &padrao) {
    Cfg c(arquivoDoNucleo(nucleo, QStringLiteral(".opt")));
    c.carregar();
    return c.valor(chave, padrao);
}

bool definirOpcaoNucleo(const QString &nucleo, const QString &chave, const QString &valor, QString *erro) {
    Cfg c(arquivoDoNucleo(nucleo, QStringLiteral(".opt")));
    c.carregar();
    c.definir(chave, valor);
    if (c.alterado() && !c.salvar()) {
        if (erro) *erro = QStringLiteral("Não consegui gravar %1.").arg(c.caminho());
        return false;
    }
    return true;
}

bool seisBotoesMegaDrive(int jogador) {
    Cfg c(remapDoNucleo(QStringLiteral("Genesis Plus GX")));
    c.carregar();
    return c.valor(QStringLiteral("input_libretro_device_p%1").arg(jogador)) == DISPOSITIVO_6B;
}

bool definirSeisBotoesMegaDrive(int jogador, bool ligado, QString *erro) {
    const QString chave = QStringLiteral("input_libretro_device_p%1").arg(jogador);
    for (const QString &nucleo : {QStringLiteral("Genesis Plus GX"), QStringLiteral("Genesis Plus GX Wide")}) {
        Cfg c(remapDoNucleo(nucleo));
        c.carregar();
        if (ligado) c.definir(chave, DISPOSITIVO_6B);
        else c.remover(chave);
        if (!c.alterado()) continue;
        if (c.chaves().isEmpty()) {   // não sobrou nada: sem o arquivo, o RetroArch nem procura
            QFile::remove(c.caminho());
            continue;
        }
        if (!c.salvar()) {
            if (erro) *erro = QStringLiteral("Não consegui gravar %1.").arg(c.caminho());
            return false;
        }
    }
    Cfg pico(arquivoDoNucleo(QStringLiteral("PicoDrive"), QStringLiteral(".opt")));
    pico.carregar();
    pico.definir(QStringLiteral("picodrive_input%1").arg(jogador),
                 ligado ? QStringLiteral("6 button pad") : QStringLiteral("3 button pad"));
    if (pico.alterado() && !pico.salvar()) {
        if (erro) *erro = QStringLiteral("Não consegui gravar %1.").arg(pico.caminho());
        return false;
    }
    return true;
}

QString pastaPerfisControle() {
    return QFileInfo(QSettings().fileName()).absolutePath() + QStringLiteral("/controle");
}

QList<PerfilControle> perfisControle() {
    QList<PerfilControle> lista;
    const QDir pasta(pastaPerfisControle());
    const QStringList arquivos = pasta.entryList({QStringLiteral("*.cfg")}, QDir::Files, QDir::Name);
    for (const QString &a : arquivos) {
        Cfg c(pasta.filePath(a));
        c.carregar();
        lista << PerfilControle{QFileInfo(a).completeBaseName(), c.valor(QStringLiteral("input_device"))};
    }
    return lista;
}

bool guardarPerfilControle(const QString &nome, const QString &arquivoAtivo, QString *erro) {
    const QString destino = arquivoPerfilGuardado(nome);
    QDir().mkpath(pastaPerfisControle());
    QFile::remove(destino);
    if (!QFile::copy(arquivoAtivo, destino)) {
        if (erro) *erro = QStringLiteral("Não consegui gravar %1.").arg(destino);
        return false;
    }
    return true;
}

namespace {
bool renomearArquivo(const QString &de, const QString &para, QString *erro) {
    if (QFileInfo::exists(para)) {
        if (erro) *erro = QStringLiteral("Já existe um perfil com esse nome.");
        return false;
    }
    if (QFile::rename(de, para)) return true;
    if (erro) *erro = QStringLiteral("Não consegui renomear %1.").arg(de);
    return false;
}
} // namespace

bool renomearPerfilControle(const QString &antigo, const QString &novo, QString *erro) {
    return renomearArquivo(arquivoPerfilGuardado(antigo), arquivoPerfilGuardado(novo), erro);
}

bool renomearPerfilTeclado(const QString &antigo, const QString &novo, QString *erro) {
    return renomearArquivo(arquivoPerfilTeclado(antigo), arquivoPerfilTeclado(novo), erro);
}

QHash<QString, QString> bindsPerfilControle(const QString &nome) {
    QHash<QString, QString> v;
    Cfg c(arquivoPerfilGuardado(nome));
    if (!c.carregar()) return v;
    const QStringList chaves = c.chaves();
    for (const QString &k : chaves) v[k] = c.valor(k);
    return v;
}

bool excluirPerfilControle(const QString &nome, QString *erro) {
    if (QFile::remove(arquivoPerfilGuardado(nome))) return true;
    if (erro) *erro = QStringLiteral("Não consegui apagar %1.").arg(arquivoPerfilGuardado(nome));
    return false;
}

QString restaurarPerfilControle(const QString &nome, QString *erro) {
    const QString origem = arquivoPerfilGuardado(nome);
    Cfg c(origem);
    if (!c.carregar() || c.valor(QStringLiteral("input_device")).isEmpty()) {
        if (erro) *erro = QStringLiteral("Não consegui ler %1.").arg(origem);
        return {};
    }
    prepararPastaPerfis();
    const QString ativo = arquivoPerfilAtivo(c.valor(QStringLiteral("input_device")),
                                             c.valor(QStringLiteral("input_vendor_id")).toInt(),
                                             c.valor(QStringLiteral("input_product_id")).toInt());
    QFile::remove(ativo);
    if (!QFile::copy(origem, ativo)) {
        if (erro) *erro = QStringLiteral("Não consegui gravar %1.").arg(ativo);
        return {};
    }
    definir({{QStringLiteral("joypad_autoconfig_dir"), pastaPerfis()}});
    return ativo;
}

void esquecerAjustes() {
    Cfg e(arquivoExtra());
    e.definir(QStringLiteral("network_cmd_enable"), QStringLiteral("true"));
    e.salvar();
}

void prepararComandos() {
    // Reaplica os ajustes do menu no retroarch.cfg (com o RetroArch fechado): se ele foi fechado
    // depois de uma mudança feita aqui, regravou o arquivo com o que tinha na memória.
    const Cfg e = extra();
    QHash<QString, QString> todos{{QStringLiteral("network_cmd_enable"), QStringLiteral("true")}};
    for (const QString &k : e.chaves()) todos.insert(k, e.valor(k));
    definir(todos);
}

bool processoAberto() {
    const QStringList pids = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &pid : pids) {
        if (!pid.front().isDigit()) continue;
        QFile f(QStringLiteral("/proc/%1/comm").arg(pid));
        if (f.open(QIODevice::ReadOnly) && f.readAll().trimmed() == "retroarch") return true;
    }
    return false;
}

void comando(const QString &cmd) {
    QUdpSocket s;
    enviar(s, cmd);
    s.waitForBytesWritten(200);
}

QString comandoComResposta(const QString &cmd, int esperaMs) {
    QUdpSocket s;
    s.bind(QHostAddress::LocalHost, 0);
    enviar(s, cmd);
    if (!s.waitForReadyRead(esperaMs)) return {};
    QByteArray dado(int(s.pendingDatagramSize()), Qt::Uninitialized);
    s.readDatagram(dado.data(), dado.size());
    return QString::fromUtf8(dado).trimmed();
}

Status status() {
    Status st;
    if (!processoAberto()) return st;
    // ex.: "GET_STATUS PLAYING mega_drive,Golden Axe (World) (v1.1),crc32=665d7df9"
    const QString r = comandoComResposta(QStringLiteral("GET_STATUS"));
    if (!r.startsWith(QLatin1String("GET_STATUS "))) {
        st.tipo = Status::SemComandos;
        return st;
    }
    const QString resto = r.mid(11);
    const QString estado = resto.section(QLatin1Char(' '), 0, 0);
    if (estado == QLatin1String("PLAYING")) st.tipo = Status::Jogando;
    else if (estado == QLatin1String("PAUSED")) st.tipo = Status::Pausado;
    else {
        st.tipo = Status::SemJogo;
        return st;
    }
    QString info = resto.section(QLatin1Char(' '), 1);
    static const QRegularExpression crc(QStringLiteral(R"(,crc32=[0-9a-fA-F]*$)"));
    info.remove(crc);
    st.sistema = info.section(QLatin1Char(','), 0, 0);
    st.jogo = info.section(QLatin1Char(','), 1);
    return st;
}

QList<Core> cores() {
    QList<Core> lista;
    const QDir pasta(paraHost(valor(QStringLiteral("libretro_directory"))));
    const QString pastaInfo = paraHost(valor(QStringLiteral("libretro_info_path")));
    const QStringList arquivos = pasta.entryList({QStringLiteral("*_libretro.so")}, QDir::Files, QDir::Name);
    for (const QString &a : arquivos) {
        Core c;
        c.arquivo = pasta.filePath(a);
        Cfg info(pastaInfo + QLatin1Char('/') + QFileInfo(a).completeBaseName() + QStringLiteral(".info"));
        info.carregar();
        const QString base = QFileInfo(a).completeBaseName().remove(QStringLiteral("_libretro"));
        c.nome = info.valor(QStringLiteral("corename"), base);
        c.exibicao = info.valor(QStringLiteral("display_name"), c.nome);
        c.extensoes = info.valor(QStringLiteral("supported_extensions")).toLower().split(QLatin1Char('|'), Qt::SkipEmptyParts);
        lista << c;
    }
    std::sort(lista.begin(), lista.end(), [](const Core &a, const Core &b) {
        return a.exibicao.localeAwareCompare(b.exibicao) < 0;
    });
    return lista;
}

Core coreDoArquivo(const QString &so) {
    const QString nome = QFileInfo(so).fileName();
    for (const Core &c : cores())
        if (QFileInfo(c.arquivo).fileName() == nome) return c;
    return {};
}

QList<ItemHistorico> historico() {
    QList<ItemHistorico> lista;
    QFile f(paraHost(valor(QStringLiteral("content_history_path"))));
    if (!f.open(QIODevice::ReadOnly)) return lista;
    const QJsonArray itens = QJsonDocument::fromJson(f.readAll()).object().value(QStringLiteral("items")).toArray();
    for (const QJsonValue &v : itens) {
        const QJsonObject o = v.toObject();
        ItemHistorico h;
        h.jogo = o.value(QStringLiteral("path")).toString().section(QLatin1Char('#'), 0, 0);
        h.core = o.value(QStringLiteral("core_path")).toString();
        h.nomeCore = o.value(QStringLiteral("core_name")).toString();
        if (!h.jogo.isEmpty()) lista << h;
    }
    return lista;
}

bool apagarHistorico(const QString &jogo, const QString &core) {
    QFile f(paraHost(valor(QStringLiteral("content_history_path"))));
    if (!f.open(QIODevice::ReadOnly)) return false;
    QJsonObject raiz = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    QJsonArray ficam;
    if (!jogo.isEmpty()) {
        const QJsonArray itens = raiz.value(QStringLiteral("items")).toArray();
        for (const QJsonValue &v : itens) {
            const QJsonObject o = v.toObject();
            if (o.value(QStringLiteral("path")).toString().section(QLatin1Char('#'), 0, 0) != jogo
                || o.value(QStringLiteral("core_path")).toString() != core)
                ficam << v;
        }
    }
    raiz.insert(QStringLiteral("items"), ficam);
    QSaveFile s(f.fileName());
    if (!s.open(QIODevice::WriteOnly)) return false;
    s.write(QJsonDocument(raiz).toJson(QJsonDocument::Indented));
    return s.commit();
}

bool precisaX11(const QString &core, const QString &jogo) {
    if (core.isEmpty() || jogo.isEmpty() || qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) return false;
    if (coreDoArquivo(core).nome != NUCLEO_SATURN) return false;
    return jogosComPistolaSaturn().contains(QFileInfo(jogo).completeBaseName());
}

QString extensaoDoJogo(const QString &caminho) {
    QString ext = QFileInfo(caminho).suffix().toLower();
    if (ext == QLatin1String("zip")) {
        QProcess p;
        p.start(QStringLiteral("unzip"), {QStringLiteral("-Z1"), caminho});
        if (p.waitForFinished(3000)) {
            const QStringList dentro = QString::fromLocal8Bit(p.readAllStandardOutput()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            for (const QString &d : dentro)
                if (!d.endsWith(QLatin1Char('/'))) return QFileInfo(d).suffix().toLower();
        }
    }
    return ext;
}

bool abrir(const QString &core, const QString &jogo, const QStringList &extras) {
    prepararComandos();
    // "--appendconfig=arquivo" em extras soma mais um arquivo aos do menu (o RetroArch aceita uma lista com |).
    QString anexos = arquivoExtra();
    QStringList resto;
    for (const QString &e : extras) {
        if (e.startsWith(QLatin1String("--appendconfig="))) anexos += QLatin1Char('|') + e.mid(15);
        else resto << e;
    }
    QStringList args{QStringLiteral("--config"), arquivoCfg(), QStringLiteral("--appendconfig"), anexos};
    if (!core.isEmpty() && !jogo.isEmpty()) args << QStringLiteral("-L") << core << jogo;
    args << resto;
    const bool x11 = precisaX11(core, jogo);
    QProcess p;
    p.setWorkingDirectory(QDir::homePath());
    if (!usaFlatpak()) {
        if (x11) {   // sem WAYLAND_DISPLAY o RetroArch usa o X11 (XWayland)
            QProcessEnvironment amb = QProcessEnvironment::systemEnvironment();
            amb.remove(QStringLiteral("WAYLAND_DISPLAY"));
            p.setProcessEnvironment(amb);
        }
        p.setProgram(QStringLiteral("retroarch"));
        p.setArguments(args);
        return p.startDetached();
    }
    args.prepend(QStringLiteral("org.libretro.RetroArch"));
    // Sem o socket do Wayland, o flatpak dá o do X11 (fallback-x11).
    if (x11) args.prepend(QStringLiteral("--nosocket=wayland"));
    args.prepend(QStringLiteral("run"));
    p.setProgram(QStringLiteral("flatpak"));
    p.setArguments(args);
    return p.startDetached();
}

bool fechar(int esperaMs) {
    if (!processoAberto()) return true;
    // Com "apertar duas vezes para sair" ligado, o primeiro QUIT só pede confirmação.
    comando(QStringLiteral("QUIT"));
    QThread::msleep(150);
    comando(QStringLiteral("QUIT"));
    for (int t = 0; t < esperaMs; t += 100) {
        QCoreApplication::processEvents();
        if (!processoAberto()) return true;
        QThread::msleep(100);
    }
    return false;
}

QString pastaSaves(const Core &core, const QString &jogo) {
    const QFileInfo fi(jogo);
    QString pasta = valor(QStringLiteral("savestates_in_content_dir")) == QLatin1String("true")
        ? fi.absolutePath()
        : paraHost(valor(QStringLiteral("savestate_directory")));
    if (valor(QStringLiteral("sort_savestates_by_content_enable")) == QLatin1String("true"))
        pasta += QLatin1Char('/') + fi.dir().dirName();
    if (valor(QStringLiteral("sort_savestates_enable")) == QLatin1String("true") && !core.nome.isEmpty())
        pasta += QLatin1Char('/') + core.nome;
    return pasta;
}

QString arquivoSlot(const QString &pasta, const QString &nomeJogo, int slot) {
    QString nome = pasta + QLatin1Char('/') + nomeJogo + QStringLiteral(".state");
    if (slot < 0) nome += QStringLiteral(".auto");
    else if (slot > 0) nome += QString::number(slot);
    return nome;
}

namespace {
struct Copia {
    QByteArray dados;
    QDateTime data;
};

/** Saves de um jogo antes de pedir ao RetroArch para salvar: para achar o que mudou e desfazer. */
struct Foto {
    QDir pasta;
    QString prefixo;                // "Jogo.state"
    QHash<QString, Copia> antes;    // nome do arquivo -> conteúdo e data
};

constexpr int SEM_SLOT = INT_MIN;

/** Saves (e miniaturas) de um jogo: nome do arquivo -> arquivo. */
QHash<QString, QFileInfo> savesDoJogo(const QDir &pasta, const QString &prefixo) {
    QHash<QString, QFileInfo> r;
    const QFileInfoList l = pasta.entryInfoList(QDir::Files);
    for (const QFileInfo &fi : l)
        if (fi.fileName().startsWith(prefixo)) r.insert(fi.fileName(), fi);
    return r;
}

Foto fotografar(const QString &arquivoDoSlot) {
    Foto f;
    const QFileInfo fi(arquivoDoSlot);
    f.pasta = fi.absoluteDir();
    f.prefixo = fi.fileName().left(fi.fileName().lastIndexOf(QLatin1String(".state"))) + QStringLiteral(".state");
    const auto saves = savesDoJogo(f.pasta, f.prefixo);
    for (auto it = saves.begin(); it != saves.end(); ++it) {
        QFile a(it->filePath());
        if (a.open(QIODevice::ReadOnly)) f.antes.insert(it.key(), {a.readAll(), it->lastModified()});
    }
    return f;
}

int numeroDoSlot(const Foto &f, const QString &nome) {
    const QString resto = nome.mid(f.prefixo.size());
    if (resto.isEmpty()) return 0;
    if (resto == QLatin1String(".auto")) return -1;
    bool ok = false;
    const int n = resto.toInt(&ok);
    return ok ? n : SEM_SLOT;
}

/** Espera o arquivo aparecer ou mudar de data. */
bool esperarMudanca(const QString &caminho, const QDateTime &antes, int esperaMs) {
    for (int t = 0; t < esperaMs; t += 50) {
        const QFileInfo fi(caminho);
        if (fi.exists() && fi.lastModified() != antes) return true;
        QThread::msleep(50);
    }
    return false;
}

/** Pede SAVE_STATE e devolve o nome do arquivo gravado (é o slot atual do RetroArch), ou "". */
QString salvarNoSlotDoRetroArch(const Foto &f, bool &comMiniatura) {
    comando(QStringLiteral("SAVE_STATE"));
    QString gravado;
    for (int t = 0; t < 5000 && gravado.isEmpty(); t += 100) {
        QThread::msleep(100);
        const auto agora = savesDoJogo(f.pasta, f.prefixo);
        for (auto it = agora.begin(); it != agora.end(); ++it) {
            if (it.key().endsWith(QLatin1String(".png"))) continue;
            if (!f.antes.contains(it.key()) || f.antes[it.key()].data != it->lastModified()) {
                gravado = it.key();
                break;
            }
        }
    }
    if (gravado.isEmpty()) return {};
    const QString png = gravado + QStringLiteral(".png");
    comMiniatura = esperarMudanca(f.pasta.filePath(png), f.antes.value(png).data, 1500);
    QThread::msleep(150);   // deixa o RetroArch terminar de escrever
    return gravado;
}

/** Devolve o arquivo (e a miniatura, se ela mudou) ao que era antes; apaga se não existia. */
void restaurar(const Foto &f, const QString &nome, bool comMiniatura) {
    QStringList nomes{nome};
    if (comMiniatura) nomes << nome + QStringLiteral(".png");
    for (const QString &n : std::as_const(nomes)) {
        const QString caminho = f.pasta.filePath(n);
        if (!f.antes.contains(n)) {
            QFile::remove(caminho);
            continue;
        }
        QSaveFile s(caminho);
        if (s.open(QIODevice::WriteOnly)) {
            s.write(f.antes[n].dados);
            s.commit();
        }
        QFile g(caminho);
        if (g.open(QIODevice::ReadWrite)) g.setFileTime(f.antes[n].data, QFileDevice::FileModificationTime);
    }
}

/** Slot atual do RetroArch: salva nele, vê qual arquivo mudou e desfaz. */
int slotDoRetroArch(const QString &arquivoDoSlot) {
    const Foto f = fotografar(arquivoDoSlot);
    bool mini = false;
    const QString g = salvarNoSlotDoRetroArch(f, mini);
    if (g.isEmpty()) return SEM_SLOT;
    restaurar(f, g, mini);
    return numeroDoSlot(f, g);
}

/** Anda de um slot a outro, um comando por vez: comandos seguidos contam como tecla segurada. */
void andarSlots(int de, int para) {
    QUdpSocket s;
    s.bind(QHostAddress::LocalHost, 0);
    const QString cmd = para > de ? QStringLiteral("STATE_SLOT_PLUS") : QStringLiteral("STATE_SLOT_MINUS");
    for (int i = 0; i < qAbs(para - de); ++i) {
        enviar(s, cmd);
        enviar(s, QStringLiteral("GET_STATUS"));
        s.waitForReadyRead(2000);
        while (s.hasPendingDatagrams()) s.receiveDatagram();
        QThread::msleep(80);
    }
}

/** Deixa o slot atual do RetroArch em n e confere. "de" = slot atual, se já se sabe. */
bool mudarSlotDoRetroArch(const QString &arquivoDoSlot, int n, int de = SEM_SLOT) {
    for (int tentativa = 0; tentativa < 3; ++tentativa) {
        if (de == SEM_SLOT) de = slotDoRetroArch(arquivoDoSlot);
        if (de == SEM_SLOT) return false;
        if (de == n && tentativa > 0) return true;
        if (de != n) andarSlots(de, n);
        de = SEM_SLOT;
    }
    return slotDoRetroArch(arquivoDoSlot) == n;
}
} // namespace

bool salvarNoSlot(const QString &destino) {
    const Foto f = fotografar(destino);
    const QString nomeDestino = QFileInfo(destino).fileName();
    const int n = numeroDoSlot(f, nomeDestino);
    if (n < 0) return false;   // nunca grava no automático

    // Salva no slot atual do RetroArch, move o arquivo para o slot escolhido e devolve
    // ao slot atual o conteúdo que ele tinha; depois muda o slot atual para o escolhido.
    bool mini = false;
    const QString gravado = salvarNoSlotDoRetroArch(f, mini);
    if (gravado.isEmpty()) return false;
    if (gravado != nomeDestino) {
        QFile::remove(destino);
        QFile::remove(destino + QStringLiteral(".png"));
        if (!QFile::rename(f.pasta.filePath(gravado), destino)) return false;
        if (mini) QFile::rename(f.pasta.filePath(gravado + QStringLiteral(".png")), destino + QStringLiteral(".png"));
        restaurar(f, gravado, mini);
    }
    return mudarSlotDoRetroArch(destino, n, numeroDoSlot(f, gravado));
}

bool carregarSlot(const QString &arquivo) {
    const int n = numeroDoSlot(fotografar(arquivo), QFileInfo(arquivo).fileName());
    if (n == SEM_SLOT) return false;
    const bool slotOk = mudarSlotDoRetroArch(arquivo, n);
    comando(QStringLiteral("LOAD_STATE_SLOT %1").arg(n));
    return slotOk;
}

QString extensaoShader() {
    const QString drv = valor(QStringLiteral("video_driver"));
    return (drv == QLatin1String("vulkan") || drv == QLatin1String("glcore")) ? QStringLiteral("slangp")
                                                                              : QStringLiteral("glslp");
}

QStringList pastasShaders() {
    const QString sub = extensaoShader() == QLatin1String("slangp") ? QStringLiteral("/shaders_slang")
                                                                    : QStringLiteral("/shaders_glsl");
    QStringList lista;
    for (const QString &base : {paraHost(valor(QStringLiteral("video_shader_dir"))), pastaConfig() + QStringLiteral("/shaders")}) {
        const QString p = QDir(base + sub).exists() ? base + sub : base;
        if (QDir(p).exists() && !lista.contains(p)) lista << p;
    }
    return lista;
}

namespace {
QString arquivoPresetGlobal() {
    return paraHost(valor(QStringLiteral("rgui_config_directory"), pastaConfig() + QStringLiteral("/config")))
        + QStringLiteral("/global.") + extensaoShader();
}
} // namespace

QString shaderAtual() {
    QFile f(arquivoPresetGlobal());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return {};
    static const QRegularExpression re(QStringLiteral(R"(^#reference\s+"([^"]+)\")"));
    while (!f.atEnd()) {
        auto m = re.match(QString::fromUtf8(f.readLine()).trimmed());
        if (m.hasMatch()) return paraHost(m.captured(1));
    }
    return f.fileName();   // preset completo salvo pelo próprio RetroArch
}

void definirShader(const QString &presetHost) {
    const QString global = arquivoPresetGlobal();
    if (presetHost.isEmpty()) {
        QFile::remove(global);
        // SET_SHADER vazio não tira o shader; o preset que só repassa a imagem dá o mesmo efeito.
        const QString puro = pastasShaders().value(0)
            + (valor(QStringLiteral("video_smooth")) == QLatin1String("true") ? QStringLiteral("/bilinear.")
                                                                              : QStringLiteral("/nearest."))
            + extensaoShader();
        if (QFileInfo::exists(puro)) comando(QStringLiteral("SET_SHADER %1").arg(paraFlatpak(puro)));
        return;
    }
    QDir().mkpath(QFileInfo(global).absolutePath());
    QSaveFile f(global);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        f.write(QStringLiteral("#reference \"%1\"\n").arg(paraFlatpak(presetHost)).toUtf8());
        f.commit();
    }
    definir({{QStringLiteral("video_shader_enable"), QStringLiteral("true")}});
    comando(QStringLiteral("SET_SHADER %1").arg(paraFlatpak(presetHost)));
}

QString pastaFiltros() { return paraHost(valor(QStringLiteral("video_filter_dir"))); }

QString filtroAtual() {
    const QString f = valor(QStringLiteral("video_filter"));
    return f.isEmpty() ? QString() : paraHost(f);
}

} // namespace Ra
