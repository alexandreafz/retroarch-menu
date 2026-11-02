#include "netplay.h"
#include "retroarch.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QEventLoop>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QNetworkReply>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QUdpSocket>
#include <QVBoxLayout>
#include <QtEndian>

namespace {

const QString APAGAR = QStringLiteral("\x01apagar-recentes");   // dado do último item da lista de jogos

const QList<QPair<QString, QString>> SERVIDORES = {
    {QStringLiteral("saopaulo"), QStringLiteral("São Paulo (Brasil)")},
    {QStringLiteral("nyc"), QStringLiteral("Nova York (EUA)")},
    {QStringLiteral("madrid"), QStringLiteral("Madri (Espanha)")},
    {QStringLiteral("singapore"), QStringLiteral("Cingapura")},
    {QStringLiteral("custom"), QStringLiteral("Outro (endereço ao lado)")},
};

constexpr quint16 PORTA_DESCOBERTA = 55435;
constexpr quint32 PERGUNTA = 0x52414E51;   // "RANQ"
constexpr quint32 RESPOSTA = 0x52414E53;   // "RANS"
constexpr int TAMANHO_ANUNCIO = 688;        // struct ad_packet do RetroArch 1.22

QString pastaDeJogos() {
    const QString p = Ra::paraHost(Ra::valor(QStringLiteral("rgui_browser_directory")));
    return p.isEmpty() || p == QLatin1String("default") || !QDir(p).exists() ? QDir::homePath() : p;
}

QString texto(const QByteArray &b, int ini, int tam) {
    const QByteArray s = b.mid(ini, tam);
    const int fim = s.indexOf('\0');
    return QString::fromUtf8(fim < 0 ? s : s.left(fim));
}

/** Interface ligada que não é ponte de máquina virtual ou de container. */
bool redeDeCasa(const QNetworkInterface &i) {
    const QString n = i.name();
    return (i.flags() & QNetworkInterface::IsUp) && !n.startsWith(QLatin1String("virbr")) && !n.startsWith(QLatin1String("docker"))
           && !n.startsWith(QLatin1String("br-")) && !n.startsWith(QLatin1String("veth"));
}

/** Há um RetroArch aberto hospedando ou conectado (aberto com --host/--connect)? */
bool emPartida() {
    const QStringList procs = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &pid : procs) {
        if (!pid.front().isDigit()) continue;
        QFile f(QStringLiteral("/proc/%1/cmdline").arg(pid));
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QList<QByteArray> args = f.readAll().split('\0');
        if (args.isEmpty() || !args[0].endsWith("retroarch")) continue;
        for (const QByteArray &a : args)
            if (a == "--host" || a == "-H" || a.startsWith("--connect") || a == "-C") return true;
    }
    return false;
}

bool vazio(const QString &v) { return v.isEmpty() || v == QLatin1String("nul"); }

QPushButton *botao(const QString &t, const QString &icone) {
    auto *b = new QPushButton(QIcon::fromTheme(icone), t);
    b->setMinimumHeight(34);
    return b;
}

} // namespace

// ---------------------------------------------------------------- escolha de jogo

EscolhaJogo::EscolhaJogo(QWidget *pai) : QWidget(pai) {
    auto *lay = new QFormLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    auto *linha = new QHBoxLayout;
    m_jogos = new QComboBox;
    m_jogos->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    m_jogos->setMinimumContentsLength(30);
    auto *outro = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open")), tr("Outro jogo…"));
    linha->addWidget(m_jogos, 1);
    linha->addWidget(outro);
    m_cores = new QComboBox;
    lay->addRow(tr("Jogo:"), linha);
    lay->addRow(tr("Núcleo:"), m_cores);
    connect(m_jogos, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_jogos->itemData(i) == APAGAR) {
            {
                const QSignalBlocker b(m_jogos);
                m_jogos->setCurrentIndex(m_ultimo);
            }
            apagarRecentes();
            return;
        }
        m_ultimo = i;
        preencherCores(m_jogos->currentData(Qt::UserRole + 1).toString());
    });
    connect(outro, &QPushButton::clicked, this, [this] {
        const QString arq = QFileDialog::getOpenFileName(this, tr("Escolher o jogo"), pastaDeJogos());
        if (!arq.isEmpty()) escolher(arq);
    });
    recarregar();
}

void EscolhaJogo::recarregar() {
    const QString atual = jogo();
    const QSignalBlocker b(m_jogos);
    m_jogos->clear();
    for (const ItemHistorico &h : Ra::historico()) {
        m_jogos->addItem(QStringLiteral("%1 — %2").arg(QFileInfo(h.jogo).completeBaseName(), h.nomeCore), h.jogo);
        m_jogos->setItemData(m_jogos->count() - 1, h.core, Qt::UserRole + 1);
        m_jogos->setItemData(m_jogos->count() - 1, h.jogo, Qt::ToolTipRole);
    }
    if (m_jogos->count()) {   // no fim da lista, separado dos jogos
        m_jogos->insertSeparator(m_jogos->count());
        m_jogos->addItem(QIcon::fromTheme(QStringLiteral("edit-clear-history")), tr("Apagar os jogos recentes…"), APAGAR);
    }
    const int i = m_jogos->findData(atual);
    m_ultimo = i >= 0 ? i : 0;
    m_jogos->setCurrentIndex(m_jogos->itemData(m_ultimo) == APAGAR ? -1 : m_ultimo);
    preencherCores(m_jogos->currentData(Qt::UserRole + 1).toString());
}

void EscolhaJogo::apagarRecentes() {
    QString pergunta = tr("Apagar todos os jogos recentes do RetroArch?");
    if (Ra::processoAberto())
        pergunta += tr("\n\nO RetroArch está aberto: se você abrir outro jogo por dentro dele, ele pode trazer a lista antiga de volta.");
    if (QMessageBox::question(this, tr("Jogos recentes"), pergunta) != QMessageBox::Yes) return;
    if (!Ra::apagarHistorico()) {
        QMessageBox::warning(this, tr("Jogos recentes"), tr("Não consegui gravar a lista de recentes."));
        return;
    }
    recarregar();
    emit recentesApagados();
}

void EscolhaJogo::escolher(const QString &jogo, const QString &nomeNucleo) {
    int i = m_jogos->findData(jogo);
    if (i < 0) {
        const QSignalBlocker b(m_jogos);
        m_jogos->insertItem(0, QFileInfo(jogo).completeBaseName(), jogo);
        m_jogos->setItemData(0, jogo, Qt::ToolTipRole);
        i = 0;
    }
    {
        const QSignalBlocker b(m_jogos);
        m_jogos->setCurrentIndex(i);
        m_ultimo = i;
    }
    preencherCores(nomeNucleo.isEmpty() ? m_jogos->itemData(i, Qt::UserRole + 1).toString() : nomeNucleo);
}

void EscolhaJogo::preencherCores(const QString &preferido) {
    m_cores->clear();
    const QString j = jogo();
    if (j.isEmpty()) return;
    const QString ext = Ra::extensaoDoJogo(j);
    QList<Core> servem;
    const QList<Core> todos = Ra::cores();
    for (const Core &c : todos)
        if (c.extensoes.contains(ext) || c.extensoes.isEmpty()) servem << c;
    if (servem.isEmpty()) servem = todos;
    for (const Core &c : std::as_const(servem)) {
        m_cores->addItem(c.exibicao, c.arquivo);
        if (!preferido.isEmpty()
            && (c.nome == preferido || QFileInfo(c.arquivo).fileName() == QFileInfo(preferido).fileName()))
            m_cores->setCurrentIndex(m_cores->count() - 1);
    }
}

QString EscolhaJogo::jogo() const { return m_jogos->currentData().toString(); }
QString EscolhaJogo::core() const { return m_cores->currentData().toString(); }

// ---------------------------------------------------------------- página

PaginaNetplay::PaginaNetplay(QWidget *pai) : QWidget(pai) {
    auto *externo = new QVBoxLayout(this);
    auto *topo = new QHBoxLayout;
    m_ligar = new QPushButton;
    m_ligar->setCheckable(true);
    m_ligar->setMinimumHeight(40);
    m_avisoLigar = new QLabel;
    m_avisoLigar->setWordWrap(true);
    topo->addWidget(m_ligar);
    topo->addWidget(m_avisoLigar, 1);
    externo->addLayout(topo);

    m_conteudo = new QWidget;
    auto *lay = new QVBoxLayout(m_conteudo);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->addWidget(criarAjustes());
    auto *abas = new QTabWidget;
    abas->addTab(criarSalas(), QIcon::fromTheme(QStringLiteral("network-workgroup")), tr("Salas públicas (internet)"));
    abas->addTab(criarHospedar(), QIcon::fromTheme(QStringLiteral("network-server")), tr("Hospedar (internet)"));
    abas->addTab(criarRedeLocal(), QIcon::fromTheme(QStringLiteral("network-wired")), tr("Rede local (LAN)"));
    lay->addWidget(abas, 1);
    externo->addWidget(m_conteudo, 1);
    lerAjustes();
    for (EscolhaJogo *e : {m_jogoHospedar, m_jogoLanHospedar, m_jogoLan})
        connect(e, &EscolhaJogo::recentesApagados, this, [this] {
            m_jogoHospedar->recarregar();
            m_jogoLanHospedar->recarregar();
            m_jogoLan->recarregar();
        });

    connect(m_ligar, &QPushButton::toggled, this, [this](bool ativo) {
        ligar(ativo);
        if (!ativo && emPartida())
            QMessageBox::information(this, tr("Netplay"),
                                     tr("O RetroArch aberto agora está numa partida de netplay: ela continua até você fechar o jogo."));
    });
    // Sempre começa desligado: ligar vale só enquanto o menu está aberto.
    QSettings().remove(QStringLiteral("netplay/ativo"));
    ligar(false);
}

void PaginaNetplay::ligar(bool ativo) {
    m_ligar->setIcon(QIcon::fromTheme(ativo ? QStringLiteral("network-connect") : QStringLiteral("network-disconnect")));
    m_ligar->setText(ativo ? tr("Netplay ligado (clique para desligar)") : tr("Netplay desligado (clique para ligar)"));
    m_avisoLigar->setText(ativo ? tr("O menu pode buscar salas, hospedar e entrar em partidas.")
                                : tr("Desligado, o menu não busca salas, não hospeda, não entra em partidas e não procura "
                                     "na rede. O RetroArch só abre a porta do netplay quando hospeda."));
    m_conteudo->setEnabled(ativo);
    if (!ativo && m_udp) {
        m_udp->deleteLater();
        m_udp = nullptr;
    }
    if (ativo && isVisible() && m_salas.isEmpty()) atualizarSalas();
}

QWidget *PaginaNetplay::criarAjustes() {
    auto *caixa = new QGroupBox(tr("Ajustes do netplay (valem para hospedar e para entrar)"));
    auto *grade = new QGridLayout(caixa);
    m_apelido = new QLineEdit;
    m_apelido->setPlaceholderText(tr("como os outros veem você"));
    m_porta = new QSpinBox;
    m_porta->setRange(1, 65535);
    m_senha = new QLineEdit;
    m_senha->setEchoMode(QLineEdit::Password);
    m_senha->setPlaceholderText(tr("vazia = sem senha"));
    m_senhaAssistir = new QLineEdit;
    m_senhaAssistir->setEchoMode(QLineEdit::Password);
    m_senhaAssistir->setPlaceholderText(tr("vazia = sem senha"));
    m_maximo = new QSpinBox;
    m_maximo->setRange(1, 31);
    m_anunciar = new QCheckBox(tr("Anunciar minha sala na lista pública"));
    m_relay = new QCheckBox(tr("Usar servidor de retransmissão (relay)"));
    m_relay->setToolTip(tr("Os outros entram pelo servidor do libretro: não precisa abrir porta no roteador.\n"
                           "Escolha o servidor mais perto de quem vai jogar."));
    m_servidor = new QComboBox;
    for (const auto &s : SERVIDORES) m_servidor->addItem(s.second, s.first);
    m_relayProprio = new QLineEdit;
    m_relayProprio->setPlaceholderText(tr("endereço do servidor"));
    m_upnp = new QCheckBox(tr("Abrir a porta no roteador sozinho (UPnP)"));
    grade->addWidget(new QLabel(tr("Apelido:")), 0, 0);
    grade->addWidget(m_apelido, 0, 1);
    grade->addWidget(new QLabel(tr("Porta:")), 0, 2);
    grade->addWidget(m_porta, 0, 3);
    grade->addWidget(new QLabel(tr("Jogadores no máximo:")), 0, 4);
    grade->addWidget(m_maximo, 0, 5);
    grade->addWidget(new QLabel(tr("Senha para jogar:")), 1, 0);
    grade->addWidget(m_senha, 1, 1);
    grade->addWidget(new QLabel(tr("Senha para assistir:")), 1, 2);
    grade->addWidget(m_senhaAssistir, 1, 3, 1, 3);
    grade->addWidget(m_relay, 2, 0, 1, 2);
    grade->addWidget(m_servidor, 2, 2, 1, 2);
    grade->addWidget(m_relayProprio, 2, 4, 1, 2);
    grade->addWidget(m_anunciar, 3, 0, 1, 2);
    grade->addWidget(m_upnp, 3, 2, 1, 4);
    grade->setColumnStretch(1, 1);
    grade->setColumnStretch(3, 1);

    const auto gravar = [](const QString &chave, const QString &valor) { Ra::definir({{chave, valor}}); };
    const auto sim = [](bool b) { return b ? QStringLiteral("true") : QStringLiteral("false"); };
    connect(m_apelido, &QLineEdit::editingFinished, this, [=] { gravar(QStringLiteral("netplay_nickname"), m_apelido->text().trimmed()); });
    connect(m_porta, &QSpinBox::editingFinished, this, [=] { gravar(QStringLiteral("netplay_ip_port"), QString::number(m_porta->value())); });
    connect(m_maximo, &QSpinBox::editingFinished, this, [=] { gravar(QStringLiteral("netplay_max_connections"), QString::number(m_maximo->value())); });
    connect(m_senha, &QLineEdit::editingFinished, this, [=] { gravar(QStringLiteral("netplay_password"), m_senha->text()); });
    connect(m_senhaAssistir, &QLineEdit::editingFinished, this, [=] { gravar(QStringLiteral("netplay_spectate_password"), m_senhaAssistir->text()); });
    connect(m_relayProprio, &QLineEdit::editingFinished, this, [=] { gravar(QStringLiteral("netplay_custom_mitm_server"), m_relayProprio->text().trimmed()); });
    connect(m_anunciar, &QCheckBox::toggled, this, [=](bool b) { gravar(QStringLiteral("netplay_public_announce"), sim(b)); });
    connect(m_upnp, &QCheckBox::toggled, this, [=](bool b) { gravar(QStringLiteral("netplay_nat_traversal"), sim(b)); });
    connect(m_relay, &QCheckBox::toggled, this, [=](bool b) {
        gravar(QStringLiteral("netplay_use_mitm_server"), sim(b));
        m_servidor->setEnabled(b);
        m_relayProprio->setEnabled(b && m_servidor->currentData() == QLatin1String("custom"));
    });
    connect(m_servidor, &QComboBox::activated, this, [=] {
        gravar(QStringLiteral("netplay_mitm_server"), m_servidor->currentData().toString());
        m_relayProprio->setEnabled(m_relay->isChecked() && m_servidor->currentData() == QLatin1String("custom"));
    });
    return caixa;
}

void PaginaNetplay::lerAjustes() {
    const QSignalBlocker b1(m_anunciar), b2(m_relay), b3(m_upnp), b4(m_servidor);
    m_apelido->setText(Ra::valor(QStringLiteral("netplay_nickname")));
    m_porta->setValue(Ra::valor(QStringLiteral("netplay_ip_port"), QStringLiteral("55435")).toInt());
    m_maximo->setValue(Ra::valor(QStringLiteral("netplay_max_connections"), QStringLiteral("3")).toInt());
    m_senha->setText(Ra::valor(QStringLiteral("netplay_password")));
    m_senhaAssistir->setText(Ra::valor(QStringLiteral("netplay_spectate_password")));
    m_relayProprio->setText(Ra::valor(QStringLiteral("netplay_custom_mitm_server")));
    m_anunciar->setChecked(Ra::valor(QStringLiteral("netplay_public_announce"), QStringLiteral("true")) == QLatin1String("true"));
    m_relay->setChecked(Ra::valor(QStringLiteral("netplay_use_mitm_server")) == QLatin1String("true"));
    m_upnp->setChecked(Ra::valor(QStringLiteral("netplay_nat_traversal"), QStringLiteral("true")) == QLatin1String("true"));
    const int i = m_servidor->findData(Ra::valor(QStringLiteral("netplay_mitm_server"), QStringLiteral("nyc")));
    m_servidor->setCurrentIndex(qMax(i, 0));
    m_servidor->setEnabled(m_relay->isChecked());
    m_relayProprio->setEnabled(m_relay->isChecked() && m_servidor->currentData() == QLatin1String("custom"));
}

QStringList PaginaNetplay::argsApelido() const {
    const QString n = m_apelido->text().trimmed();
    return n.isEmpty() ? QStringList{} : QStringList{QStringLiteral("--nick"), n};
}

void PaginaNetplay::mostrar() {
    lerAjustes();
    if (!m_ligar->isChecked()) return;
    m_jogoHospedar->recarregar();
    m_jogoLan->recarregar();
    m_jogoLanHospedar->recarregar();
    QStringList ips;
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces()) {
        if (!redeDeCasa(i)) continue;
        for (const QNetworkAddressEntry &e : i.addressEntries())
            if (e.ip().protocol() == QAbstractSocket::IPv4Protocol && !e.ip().isLoopback() && e.ip().isPrivateUse())
                ips << e.ip().toString();
    }
    m_enderecos->setText(ips.isEmpty()
        ? tr("Não achei um endereço de rede local neste computador.")
        : tr("Na rede local, os outros entram pelo endereço <b>%1</b>, porta <b>%2</b> "
             "(ou acham a partida sozinhos na aba “Rede local”).").arg(ips.join(QStringLiteral(", "))).arg(m_porta->value()));
    m_enderecosLan->setText(ips.isEmpty()
        ? tr("Não achei um endereço de rede local neste computador.")
        : tr("Os outros acham a partida em “Procurar partidas na rede” ou entram pelo endereço <b>%1</b>, porta <b>%2</b>. "
             "Se o firewall deste PC barrar, libere a porta: <tt>sudo ufw allow %2</tt>.")
              .arg(ips.join(QStringLiteral(", "))).arg(m_porta->value()));
    if (m_salas.isEmpty()) atualizarSalas();
}

// ---------------------------------------------------------------- salas públicas

QWidget *PaginaNetplay::criarSalas() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    auto *topo = new QHBoxLayout;
    auto *atualizar = botao(tr("Atualizar a lista (F5)"), QStringLiteral("view-refresh"));
    m_filtro = new QLineEdit;
    m_filtro->setPlaceholderText(tr("Procurar jogo, jogador ou núcleo…"));
    m_filtro->setClearButtonEnabled(true);
    m_soConectaveis = new QCheckBox(tr("Só salas em que dá para entrar"));
    m_soConectaveis->setChecked(true);
    m_soTenho = new QCheckBox(tr("Só jogos que eu tenho"));
    topo->addWidget(atualizar);
    topo->addWidget(m_filtro, 1);
    topo->addWidget(m_soConectaveis);
    topo->addWidget(m_soTenho);
    lay->addLayout(topo);
    m_tabela = new QTableWidget(0, 7);
    m_tabela->setHorizontalHeaderLabels({tr("Jogo"), tr("Jogador"), tr("País"), tr("Núcleo"), tr("RetroArch"),
                                         tr("Senha"), tr("Conexão")});
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_tabela->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tabela->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tabela->setSortingEnabled(true);
    m_tabela->sortByColumn(0, Qt::AscendingOrder);
    lay->addWidget(m_tabela, 1);
    auto *baixo = new QHBoxLayout;
    m_estadoSalas = new QLabel;
    m_estadoSalas->setWordWrap(true);
    auto *entrar = botao(tr("Entrar na sala (Enter)"), QStringLiteral("go-next"));
    baixo->addWidget(m_estadoSalas, 1);
    baixo->addWidget(entrar);
    lay->addLayout(baixo);
    auto *nota = new QLabel(tr("Para entrar é preciso ter o mesmo jogo (a mesma ROM) e o mesmo núcleo de quem hospeda; "
                               "o menu procura o jogo nos recentes e na pasta de jogos. Versões diferentes do RetroArch "
                               "ou do núcleo podem não sincronizar."));
    nota->setWordWrap(true);
    lay->addWidget(nota);

    m_rede = new QNetworkAccessManager(this);
    connect(atualizar, &QPushButton::clicked, this, &PaginaNetplay::atualizarSalas);
    auto *f5 = new QShortcut(QKeySequence(Qt::Key_F5), w);
    connect(f5, &QShortcut::activated, this, &PaginaNetplay::atualizarSalas);
    connect(m_filtro, &QLineEdit::textChanged, this, &PaginaNetplay::mostrarSalas);
    connect(m_soConectaveis, &QCheckBox::toggled, this, &PaginaNetplay::mostrarSalas);
    connect(m_soTenho, &QCheckBox::toggled, this, &PaginaNetplay::mostrarSalas);
    connect(entrar, &QPushButton::clicked, this, &PaginaNetplay::entrarNaSala);
    connect(m_tabela, &QTableWidget::cellActivated, this, &PaginaNetplay::entrarNaSala);
    return w;
}

namespace {
template <typename Sala>
QList<Sala> lerSalas(const QByteArray &json) {
    QList<Sala> salas;
    const QJsonArray lista = QJsonDocument::fromJson(json).array();
    for (const QJsonValue &v : lista) {
        const QJsonObject f = v.toObject().value(QStringLiteral("fields")).toObject();
        Sala s;
        s.id = f.value(QStringLiteral("id")).toInteger();
        s.jogador = f.value(QStringLiteral("username")).toString();
        s.pais = f.value(QStringLiteral("country")).toString().toUpper();
        s.jogo = f.value(QStringLiteral("game_name")).toString();
        s.crc = f.value(QStringLiteral("game_crc")).toString();
        s.nucleo = f.value(QStringLiteral("core_name")).toString();
        s.versaoNucleo = f.value(QStringLiteral("core_version")).toString();
        s.versaoRa = f.value(QStringLiteral("retroarch_version")).toString();
        s.ip = f.value(QStringLiteral("ip")).toString();
        s.porta = f.value(QStringLiteral("port")).toInt();
        s.ipRelay = f.value(QStringLiteral("mitm_ip")).toString();
        s.portaRelay = f.value(QStringLiteral("mitm_port")).toInt();
        s.sessao = f.value(QStringLiteral("mitm_session")).toString();
        s.senha = f.value(QStringLiteral("has_password")).toBool();
        s.conectavel = f.value(QStringLiteral("connectable")).toBool();
        salas << s;
    }
    return salas;
}
const QUrl LOBBY(QStringLiteral("http://lobby.libretro.com/list"));
} // namespace

void PaginaNetplay::atualizarSalas() {
    if (!m_ligar->isChecked()) return;
    m_estadoSalas->setText(tr("Buscando as salas em lobby.libretro.com…"));
    QNetworkReply *r = m_rede->get(QNetworkRequest(LOBBY));
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError) {
            m_estadoSalas->setText(tr("Não consegui buscar as salas: %1").arg(r->errorString()));
            return;
        }
        m_salas = lerSalas<Sala>(r->readAll());
        mostrarSalas();
    });
}

bool PaginaNetplay::buscarSalas(QList<Sala> &salas, QString *erro) {
    QNetworkReply *r = m_rede->get(QNetworkRequest(LOBBY));
    QEventLoop espera;
    QTimer::singleShot(10000, &espera, &QEventLoop::quit);
    connect(r, &QNetworkReply::finished, &espera, &QEventLoop::quit);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    espera.exec();
    QApplication::restoreOverrideCursor();
    r->deleteLater();
    if (!r->isFinished() || r->error() != QNetworkReply::NoError) {
        if (erro) *erro = r->isFinished() ? r->errorString() : tr("o servidor não respondeu");
        r->abort();
        return false;
    }
    salas = lerSalas<Sala>(r->readAll());
    return true;
}

void PaginaNetplay::mostrarSalas() {
    const QString filtro = m_filtro->text().trimmed();
    const bool soTenho = m_soTenho->isChecked();
    m_tabela->setSortingEnabled(false);
    m_tabela->setRowCount(0);
    int mostradas = 0;
    for (int i = 0; i < m_salas.size(); ++i) {
        const Sala &s = m_salas[i];
        const bool relay = !s.sessao.isEmpty() && !s.ipRelay.isEmpty();
        if (m_soConectaveis->isChecked() && !s.conectavel && !relay) continue;
        if (!filtro.isEmpty() && !s.jogo.contains(filtro, Qt::CaseInsensitive) && !s.jogador.contains(filtro, Qt::CaseInsensitive)
            && !s.nucleo.contains(filtro, Qt::CaseInsensitive))
            continue;
        if (soTenho && acharJogo(s.jogo).isEmpty()) continue;
        const int l = m_tabela->rowCount();
        m_tabela->insertRow(l);
        auto *jogo = new QTableWidgetItem(s.jogo);
        jogo->setData(Qt::UserRole, i);
        jogo->setToolTip(tr("CRC %1").arg(s.crc));
        m_tabela->setItem(l, 0, jogo);
        m_tabela->setItem(l, 1, new QTableWidgetItem(s.jogador));
        m_tabela->setItem(l, 2, new QTableWidgetItem(s.pais));
        auto *nucleo = new QTableWidgetItem(acharCore(s.nucleo).isEmpty() ? tr("%1 (não instalado)").arg(s.nucleo) : s.nucleo);
        nucleo->setToolTip(s.versaoNucleo);
        m_tabela->setItem(l, 3, nucleo);
        m_tabela->setItem(l, 4, new QTableWidgetItem(s.versaoRa));
        m_tabela->setItem(l, 5, new QTableWidgetItem(s.senha ? tr("sim") : QString()));
        m_tabela->setItem(l, 6, new QTableWidgetItem(relay ? tr("relay") : s.conectavel ? tr("direta") : tr("pode falhar")));
        ++mostradas;
    }
    m_tabela->setSortingEnabled(true);
    m_estadoSalas->setText(tr("%1 de %2 salas.").arg(mostradas).arg(m_salas.size()));
}

QString PaginaNetplay::acharCore(const QString &nomeNucleo) const {
    // Tem de ser o mesmo núcleo: "Genesis Plus GX" não é o "Genesis Plus GX Wide".
    for (const Core &c : Ra::cores())
        if (c.nome.compare(nomeNucleo, Qt::CaseInsensitive) == 0) return c.arquivo;
    return {};
}

QString PaginaNetplay::acharJogo(const QString &nome) {
    const QString chave = nome.toLower();
    for (const ItemHistorico &h : Ra::historico())
        if (QFileInfo(h.jogo).completeBaseName().toLower() == chave) return h.jogo;
    if (!m_indexado) {   // uma vez só: a pasta de jogos pode ser grande
        QApplication::setOverrideCursor(Qt::WaitCursor);
        QDirIterator it(pastaDeJogos(), QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QFileInfo fi(it.next());
            m_indice.insert(fi.completeBaseName().toLower(), fi.absoluteFilePath());
        }
        QApplication::restoreOverrideCursor();
        m_indexado = true;
    }
    return m_indice.value(chave);
}

void PaginaNetplay::entrarNaSala() {
    if (!m_ligar->isChecked()) return;
    const int linha = m_tabela->currentRow();
    if (linha < 0) return;
    Sala s = m_salas.value(m_tabela->item(linha, 0)->data(Qt::UserRole).toInt());
    // A lista pode estar velha: a sala tem de continuar aberta (e a sessão do relay pode ter mudado).
    QList<Sala> agora;
    QString erro;
    if (buscarSalas(agora, &erro)) {
        bool aberta = false;
        for (const Sala &a : std::as_const(agora))
            if (a.id == s.id) {
                s = a;
                aberta = true;
            }
        m_salas = agora;
        mostrarSalas();
        if (!aberta) {
            QMessageBox::information(this, tr("Netplay"), tr("A sala de %1 (%2) já fechou.").arg(s.jogador, s.jogo));
            return;
        }
    }
    const QString core = acharCore(s.nucleo);
    if (core.isEmpty()) {
        QMessageBox::information(this, tr("Netplay"), tr("O núcleo “%1” não está instalado. Instale-o na página Núcleos.").arg(s.nucleo));
        return;
    }
    QString jogo = acharJogo(s.jogo);
    if (jogo.isEmpty()) {
        if (QMessageBox::question(this, tr("Netplay"),
                                  tr("Não achei “%1” nos recentes nem na pasta de jogos.\nEscolher o arquivo do jogo?").arg(s.jogo))
            != QMessageBox::Yes)
            return;
        jogo = QFileDialog::getOpenFileName(this, tr("Arquivo de “%1”").arg(s.jogo), pastaDeJogos());
        if (jogo.isEmpty()) return;
    }
    const bool relay = !s.sessao.isEmpty() && !s.ipRelay.isEmpty();
    if (!relay && !s.conectavel
        && QMessageBox::question(this, tr("Netplay"), tr("Essa sala não aceita conexão direta (a porta de quem hospeda está "
                                                         "fechada). Tentar mesmo assim?"))
               != QMessageBox::Yes)
        return;
    if (s.senha) {
        bool ok = false;
        const QString senha = QInputDialog::getText(this, tr("Netplay"), tr("Senha da sala de %1:").arg(s.jogador),
                                                    QLineEdit::Password, {}, &ok);
        if (!ok) return;
        Ra::definir({{QStringLiteral("netplay_password"), senha}});
        m_senha->setText(senha);
    }
    QStringList extras;
    if (relay)
        extras << QStringLiteral("--connect") << s.ipRelay << QStringLiteral("--port") << QString::number(s.portaRelay)
               << QStringLiteral("--mitm-session=") + s.sessao;
    else
        extras << QStringLiteral("--connect") << s.ip << QStringLiteral("--port") << QString::number(s.porta);
    emit jogar(jogo, core, extras + argsApelido());
}

// ---------------------------------------------------------------- hospedar

QWidget *PaginaNetplay::criarHospedar() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    auto *aberto = new QGroupBox(tr("Jogo que já está aberto"));
    auto *la = new QHBoxLayout(aberto);
    auto *hospedarAberto = botao(tr("Hospedar o jogo aberto"), QStringLiteral("network-server"));
    la->addWidget(new QLabel(tr("Começa a hospedar sem fechar o jogo (de novo, para de hospedar).")), 1);
    la->addWidget(hospedarAberto);
    lay->addWidget(aberto);
    auto *outro = new QGroupBox(tr("Abrir um jogo já hospedando"));
    auto *lo = new QVBoxLayout(outro);
    m_jogoHospedar = new EscolhaJogo;
    lo->addWidget(m_jogoHospedar);
    auto *hospedar = botao(tr("Abrir e hospedar"), QStringLiteral("media-playback-start"));
    auto *lh = new QHBoxLayout;
    lh->addStretch(1);
    lh->addWidget(hospedar);
    lo->addLayout(lh);
    lay->addWidget(outro);
    m_enderecos = new QLabel;
    m_enderecos->setWordWrap(true);
    lay->addWidget(m_enderecos);
    auto *nota = new QLabel(tr("<b>Pela internet:</b> marque “Anunciar minha sala na lista pública” para a sala aparecer "
                               "em “Salas públicas”. Com o relay ligado ninguém precisa abrir porta; sem ele, a porta "
                               "(%1 por padrão) tem de estar aberta no roteador (o UPnP tenta abrir sozinho).<br>"
                               "<b>Só na rede local:</b> use a aba “Rede local (LAN)”, que hospeda sem anunciar na internet.")
                                .arg(55435));
    nota->setWordWrap(true);
    lay->addWidget(nota);
    lay->addStretch(1);
    connect(hospedarAberto, &QPushButton::clicked, this, &PaginaNetplay::hospedarAberto);
    connect(hospedar, &QPushButton::clicked, this, &PaginaNetplay::hospedar);
    return w;
}

void PaginaNetplay::hospedar() {
    if (!m_ligar->isChecked()) return;
    if (m_jogoHospedar->jogo().isEmpty() || m_jogoHospedar->core().isEmpty()) {
        QMessageBox::information(this, tr("Netplay"), tr("Escolha o jogo e o núcleo."));
        return;
    }
    emit jogar(m_jogoHospedar->jogo(), m_jogoHospedar->core(),
               QStringList{QStringLiteral("--host"), QStringLiteral("--port"), QString::number(m_porta->value())} + argsApelido());
}

void PaginaNetplay::hospedarAberto() {
    if (!m_ligar->isChecked()) return;
    if (!Ra::status().temJogo()) {
        QMessageBox::information(this, tr("Netplay"), tr("Não há jogo aberto no RetroArch. Use “Abrir e hospedar”."));
        return;
    }
    Ra::comando(QStringLiteral("NETPLAY_HOST_TOGGLE"));
    QMessageBox::information(this, tr("Netplay"),
                             tr("Pedi ao RetroArch para começar (ou parar) de hospedar. A mensagem aparece na tela do jogo.\n"
                                "Os ajustes acima valem; se mudou algum agora, ele só vale depois de reabrir o jogo."));
}

// ---------------------------------------------------------------- rede local

void PaginaNetplay::hospedarNaRede() {
    if (!m_ligar->isChecked()) return;
    if (m_jogoLanHospedar->jogo().isEmpty() || m_jogoLanHospedar->core().isEmpty()) {
        QMessageBox::information(this, tr("Netplay"), tr("Escolha o jogo e o núcleo."));
        return;
    }
    // Só nesta abertura: o arquivo vai junto no --appendconfig e não muda os ajustes de internet.
    const QString arq = Ra::pastaConfig() + QStringLiteral("/retroarch-menu-lan.cfg");
    QFile f(arq);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("Netplay"), tr("Não consegui gravar %1.").arg(arq));
        return;
    }
    f.write("# Gravado pelo Menu do RetroArch para hospedar só na rede local.\n"
            "netplay_public_announce = \"false\"\n"
            "netplay_use_mitm_server = \"false\"\n"
            "netplay_nat_traversal = \"false\"\n");
    f.close();
    emit jogar(m_jogoLanHospedar->jogo(), m_jogoLanHospedar->core(),
               QStringList{QStringLiteral("--host"), QStringLiteral("--port"), QString::number(m_porta->value()),
                           QStringLiteral("--appendconfig=") + arq}
                   + argsApelido());
}

QWidget *PaginaNetplay::criarRedeLocal() {
    auto *w = new QWidget;
    auto *externo = new QVBoxLayout(w);

    auto *caixaHospedar = new QGroupBox(tr("Hospedar para quem está nesta rede"));
    auto *lh0 = new QVBoxLayout(caixaHospedar);
    m_jogoLanHospedar = new EscolhaJogo;
    lh0->addWidget(m_jogoLanHospedar);
    auto *linhaHospedar = new QHBoxLayout;
    m_enderecosLan = new QLabel;
    m_enderecosLan->setWordWrap(true);
    auto *hospedarLan = botao(tr("Hospedar na rede local"), QStringLiteral("network-server"));
    hospedarLan->setToolTip(tr("Abre o jogo hospedando sem anunciar na lista pública, sem relay e sem UPnP: "
                               "só quem está na sua rede encontra a partida."));
    linhaHospedar->addWidget(m_enderecosLan, 1);
    linhaHospedar->addWidget(hospedarLan);
    lh0->addLayout(linhaHospedar);
    externo->addWidget(caixaHospedar);

    auto *caixaEntrar = new QGroupBox(tr("Entrar numa partida desta rede"));
    auto *lay = new QVBoxLayout(caixaEntrar);
    externo->addWidget(caixaEntrar, 1);
    connect(hospedarLan, &QPushButton::clicked, this, &PaginaNetplay::hospedarNaRede);
    auto *topo = new QHBoxLayout;
    auto *procurar = botao(tr("Procurar partidas na rede (F5)"), QStringLiteral("edit-find"));
    m_estadoLan = new QLabel;
    topo->addWidget(procurar);
    topo->addWidget(m_estadoLan, 1);
    lay->addLayout(topo);
    m_achadas = new QListWidget;
    lay->addWidget(m_achadas, 1);
    auto *form = new QFormLayout;
    auto *linha = new QHBoxLayout;
    m_ip = new QLineEdit;
    m_ip->setPlaceholderText(tr("endereço de quem hospeda, ex.: 192.168.0.10"));
    m_portaLan = new QSpinBox;
    m_portaLan->setRange(1, 65535);
    m_portaLan->setValue(55435);
    linha->addWidget(m_ip, 1);
    linha->addWidget(new QLabel(tr("Porta:")));
    linha->addWidget(m_portaLan);
    form->addRow(tr("Entrar em:"), linha);
    lay->addLayout(form);
    m_jogoLan = new EscolhaJogo;
    lay->addWidget(m_jogoLan);
    auto *lh = new QHBoxLayout;
    auto *entrar = botao(tr("Entrar na partida (Enter)"), QStringLiteral("go-next"));
    lh->addStretch(1);
    lh->addWidget(entrar);
    lay->addLayout(lh);

    auto *f5 = new QShortcut(QKeySequence(Qt::Key_F5), w);
    connect(f5, &QShortcut::activated, this, &PaginaNetplay::procurarNaRede);
    connect(procurar, &QPushButton::clicked, this, &PaginaNetplay::procurarNaRede);
    connect(entrar, &QPushButton::clicked, this, &PaginaNetplay::entrarNaRede);
    connect(m_achadas, &QListWidget::itemActivated, this, &PaginaNetplay::entrarNaRede);
    connect(m_achadas, &QListWidget::currentRowChanged, this, [this](int i) {
        if (i < 0 || i >= m_partidas.size()) return;
        const Partida &p = m_partidas[i];
        m_ip->setText(p.ip);
        m_portaLan->setValue(p.porta);
        const QString jogo = acharJogo(p.jogo);
        if (!jogo.isEmpty()) m_jogoLan->escolher(jogo, p.nucleo);
    });
    return w;
}

void PaginaNetplay::procurarNaRede() {
    if (!m_ligar->isChecked()) return;
    // Porta só enquanto espera as respostas: fecha depois dos 2 s.
    delete m_udp;
    m_udp = new QUdpSocket(this);
    m_udp->bind(QHostAddress::AnyIPv4, 0);
    connect(m_udp, &QUdpSocket::readyRead, this, &PaginaNetplay::lerRespostas);
    m_partidas.clear();
    m_achadas->clear();
    QByteArray pergunta(4, '\0');
    qToBigEndian<quint32>(PERGUNTA, pergunta.data());
    // Broadcast para a rede e também direto para este computador (uma partida hospedada aqui
    // não recebe o broadcast se o firewall barra a entrada).
    QList<QHostAddress> destinos{QHostAddress::Broadcast};
    for (const QNetworkInterface &i : QNetworkInterface::allInterfaces())
        for (const QNetworkAddressEntry &e : i.addressEntries()) {
            if (!redeDeCasa(i) || e.ip().protocol() != QAbstractSocket::IPv4Protocol || e.ip().isLoopback()) continue;
            if (!e.broadcast().isNull() && !destinos.contains(e.broadcast())) destinos << e.broadcast();
            if (!destinos.contains(e.ip())) destinos << e.ip();
        }
    for (const QHostAddress &d : std::as_const(destinos)) m_udp->writeDatagram(pergunta, d, PORTA_DESCOBERTA);
    m_estadoLan->setText(tr("Procurando…"));
    QTimer::singleShot(2000, this, [this, socket = m_udp] {
        if (socket == m_udp) {
            m_udp->deleteLater();
            m_udp = nullptr;
        }
        m_estadoLan->setText(m_partidas.isEmpty()
            ? tr("Nenhuma partida achada. Quem hospeda tem de estar com o jogo aberto e hospedando; "
                 "se não aparecer, digite o endereço abaixo.")
            : tr("%n partida(s) achada(s).", nullptr, int(m_partidas.size())));
    });
}

void PaginaNetplay::lerRespostas() {
    while (m_udp->hasPendingDatagrams()) {
        const QNetworkDatagram d = m_udp->receiveDatagram();
        const QByteArray b = d.data();
        if (b.size() < TAMANHO_ANUNCIO || qFromBigEndian<quint32>(b.constData()) != RESPOSTA) continue;
        Partida p;
        p.porta = qFromBigEndian<qint32>(b.constData() + 8);
        p.senha = qFromBigEndian<quint32>(b.constData() + 12) != 0;
        p.jogador = texto(b, 16, 32);
        p.nucleo = texto(b, 80, 32);
        p.versaoRa = texto(b, 144, 32);
        p.jogo = texto(b, 176, 256);
        QHostAddress origem = d.senderAddress();
        bool ok = false;
        const quint32 v4 = origem.toIPv4Address(&ok);
        p.ip = ok ? QHostAddress(v4).toString() : origem.toString();
        bool repetida = false;
        for (const Partida &q : std::as_const(m_partidas)) repetida = repetida || (q.ip == p.ip && q.porta == p.porta);
        if (repetida) continue;
        m_partidas << p;
        m_achadas->addItem(tr("%1 — %2 (%3)   %4:%5%6")
                               .arg(p.jogo, p.jogador.isEmpty() ? tr("sem apelido") : p.jogador, p.nucleo, p.ip)
                               .arg(p.porta)
                               .arg(p.senha ? tr("   com senha") : QString()));
        if (m_achadas->count() == 1) m_achadas->setCurrentRow(0);
    }
}

void PaginaNetplay::entrarNaRede() {
    if (!m_ligar->isChecked()) return;
    const QString ip = m_ip->text().trimmed();
    if (ip.isEmpty()) {
        QMessageBox::information(this, tr("Netplay"), tr("Escolha uma partida achada ou digite o endereço de quem hospeda."));
        return;
    }
    if (m_jogoLan->jogo().isEmpty() || m_jogoLan->core().isEmpty()) {
        QMessageBox::information(this, tr("Netplay"), tr("Escolha o mesmo jogo e o mesmo núcleo de quem hospeda."));
        return;
    }
    const int i = m_achadas->currentRow();
    if (i >= 0 && i < m_partidas.size() && m_partidas[i].ip == ip && m_partidas[i].senha) {
        bool ok = false;
        const QString senha = QInputDialog::getText(this, tr("Netplay"), tr("Senha da partida:"), QLineEdit::Password, {}, &ok);
        if (!ok) return;
        Ra::definir({{QStringLiteral("netplay_password"), senha}});
        m_senha->setText(senha);
    }
    emit jogar(m_jogoLan->jogo(), m_jogoLan->core(),
               QStringList{QStringLiteral("--connect"), ip, QStringLiteral("--port"), QString::number(m_portaLan->value())}
                   + argsApelido());
}
