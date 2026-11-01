#include "janela.h"
#include "atalho.h"
#include "controles.h"
#include "netplay.h"
#include "nucleos.h"

#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDirIterator>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QRegularExpression>
#include <QPushButton>
#include <QSettings>
#include <QTreeWidgetItemIterator>
#include <QSet>
#include <QScrollBar>
#include <QShortcut>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QTreeView>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

QPushButton *botao(const QString &texto, const QString &icone) {
    auto *b = new QPushButton(QIcon::fromTheme(icone), texto);
    b->setMinimumHeight(40);
    return b;
}

QString nomeJogo(const QString &caminho) { return QFileInfo(caminho).completeBaseName(); }

QPixmap miniatura(const QString &png, const QSize &tam, const QString &texto) {
    QPixmap p(tam);
    p.fill(Qt::transparent);
    QPainter g(&p);
    QPixmap img(png);
    if (!img.isNull()) {
        img = img.scaled(tam, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        g.drawPixmap((tam.width() - img.width()) / 2, (tam.height() - img.height()) / 2, img);
    } else {
        g.setPen(QApplication::palette().color(QPalette::Mid));
        g.drawRect(p.rect().adjusted(0, 0, -1, -1));
        g.setPen(QApplication::palette().color(QPalette::PlaceholderText));
        g.drawText(p.rect(), Qt::AlignCenter, texto);
    }
    return p;
}

} // namespace

Janela::Janela(QWidget *pai) : QMainWindow(pai) {
    setWindowTitle(tr("Menu do RetroArch"));
    setWindowIcon(QIcon::fromTheme(QStringLiteral("org.libretro.RetroArch"), QIcon::fromTheme(QStringLiteral("input-gaming"))));
    resize(980, 640);

    if (!Ra::instalado())
        QMessageBox::warning(this, windowTitle(), Ra::usaFlatpak()
            ? tr("O RetroArch do flatpak (org.libretro.RetroArch) não foi encontrado. Veja em Opções.")
            : tr("O comando retroarch não foi encontrado. Veja em Opções."));
    Ra::prepararComandos();

    auto *central = new QWidget;
    auto *lay = new QHBoxLayout(central);
    auto *menu = m_menu = new QListWidget;
    menu->setIconSize(QSize(28, 28));
    menu->setFixedWidth(200);
    menu->setSpacing(3);
    m_paginas = new QStackedWidget;
    lay->addWidget(menu);
    lay->addWidget(m_paginas, 1);
    setCentralWidget(central);

    const QList<QPair<QString, QString>> itens = {
        {tr("Jogo"), QStringLiteral("media-playback-start")},
        {tr("Carregar jogo"), QStringLiteral("document-open")},
        {tr("Saves"), QStringLiteral("document-save")},
        {tr("Filtros"), QStringLiteral("color-management")},
        {tr("Controles"), QStringLiteral("input-gaming")},
        {tr("Núcleos"), QStringLiteral("preferences-plugin")},
        {tr("Netplay"), QStringLiteral("network-workgroup")},
        {tr("Opções"), QStringLiteral("configure")},
    };
    for (const auto &i : itens) new QListWidgetItem(QIcon::fromTheme(i.second), i.first, menu);
    m_paginas->addWidget(criarPaginaJogo());
    m_paginas->addWidget(criarPaginaCarregar());
    m_paginas->addWidget(criarPaginaSaves());
    m_paginas->addWidget(criarPaginaFiltros());
    m_paginas->addWidget(m_controles = new PaginaControles);
    connect(m_controles, &PaginaControles::teclasMudaram, this, &Janela::atualizarTeclas);
    m_paginas->addWidget(m_nucleos = new PaginaNucleos);
    connect(m_nucleos, &PaginaNucleos::nucleosMudaram, this, &Janela::atualizarFiltrosDeJogos);
    m_paginas->addWidget(m_netplay = new PaginaNetplay);
    connect(m_netplay, &PaginaNetplay::jogar, this,
            [this](const QString &jogo, const QString &core, const QStringList &extras) { jogar(jogo, core, -2, extras); });
    m_paginas->addWidget(criarPaginaOpcoes());
    connect(menu, &QListWidget::currentRowChanged, m_paginas, &QStackedWidget::setCurrentIndex);
    connect(menu, &QListWidget::currentRowChanged, this, [this](int i) {
        atualizarTeclas();   // podem ter mudado na página Controles
        if (i == 2) atualizarSlots();
        if (i == 4) m_controles->recarregar();
        if (i == 5) m_nucleos->mostrar();
        if (i == 6) m_netplay->mostrar();
    });

    atualizarTeclas();

    m_barra = new QLabel;
    statusBar()->addWidget(m_barra, 1);
    auto *esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(esc, &QShortcut::activated, this, &QWidget::close);

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &Janela::atualizarStatus);
    timer->start(2000);
    atualizarStatus();
    // Sem jogo aberto, a primeira coisa a fazer é escolher um.
    menu->setCurrentRow(m_status.temJogo() ? 0 : 1);
}

void Janela::capturar(const QString &pasta) {
    QDir().mkpath(pasta);
    for (int i = 0; i < m_paginas->count(); ++i) {
        m_menu->setCurrentRow(i);
        QApplication::processEvents();
        grab().save(QStringLiteral("%1/%2.png").arg(pasta).arg(i, 2, 10, QLatin1Char('0')));
    }
}

// ---------------------------------------------------------------- status

void Janela::atualizarStatus() {
    m_status = Ra::status();
    QString t, d;
    switch (m_status.tipo) {
    case Status::Fechado:
        t = tr("RetroArch fechado");
        d = tr("Escolha um jogo em “Carregar jogo”.");
        break;
    case Status::SemComandos:
        t = tr("RetroArch aberto sem os comandos do menu");
        d = tr("Ele foi aberto antes de o menu ligar os comandos. Feche e abra de novo (pelo menu ou não) "
               "para poder salvar, carregar e trocar filtros daqui.");
        break;
    case Status::SemJogo:
        t = tr("RetroArch aberto, sem jogo");
        d = tr("Escolha um jogo em “Carregar jogo”.");
        break;
    case Status::Jogando:
    case Status::Pausado:
        t = m_status.jogo;
        d = tr("Sistema: %1 — %2").arg(m_status.sistema,
                                      m_status.tipo == Status::Pausado ? tr("pausado enquanto o menu está na frente")
                                                                       : tr("rodando"));
        break;
    }
    m_titulo->setText(t);
    m_detalhe->setText(d);
    for (QPushButton *b : std::as_const(m_soComJogo)) b->setEnabled(m_status.temJogo());
    m_voltar->setText(m_status.temJogo() ? tr("Voltar ao jogo (Esc)") : tr("Fechar o menu (Esc)"));
    m_abrirRa->setEnabled(m_status.tipo == Status::Fechado);
    m_sairRa->setEnabled(m_status.tipo != Status::Fechado);
    m_barra->setText(m_status.temJogo() ? tr("Jogando: %1").arg(m_status.jogo) : t);
    m_salvar->setEnabled(m_status.temJogo());
}

bool Janela::jogoAtual(QString &jogo, Core &core) const {
    const QList<ItemHistorico> hist = Ra::historico();
    for (const ItemHistorico &h : hist) {
        if (m_status.temJogo() && nomeJogo(h.jogo) != m_status.jogo) continue;
        jogo = h.jogo;
        core = Ra::coreDoArquivo(h.core);
        return !core.arquivo.isEmpty();
    }
    return false;
}

// ---------------------------------------------------------------- Jogo

QWidget *Janela::criarPaginaJogo() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    m_titulo = new QLabel;
    QFont f = m_titulo->font();
    f.setPointSizeF(f.pointSizeF() * 1.6);
    f.setBold(true);
    m_titulo->setFont(f);
    m_titulo->setWordWrap(true);
    m_detalhe = new QLabel;
    m_detalhe->setWordWrap(true);
    lay->addWidget(m_titulo);
    lay->addWidget(m_detalhe);
    lay->addSpacing(12);

    auto *voltar = m_voltar = botao(tr("Voltar ao jogo (Esc)"), QStringLiteral("go-previous"));
    auto *captura = botao(tr("Captura de tela"), QStringLiteral("camera-photo"));
    auto *fecharJogo = botao(tr("Fechar o jogo"), QStringLiteral("media-playback-stop"));
    m_abrirRa = botao(tr("Abrir o RetroArch sem jogo (sem tecla)"), QStringLiteral("org.libretro.RetroArch"));
    m_sairRa = botao(tr("Sair do RetroArch"), QStringLiteral("application-exit"));
    m_soComJogo = {captura, fecharJogo};
    registrarTecla(captura, tr("Captura de tela"), QStringLiteral("input_screenshot"));
    registrarTecla(fecharJogo, tr("Fechar o jogo"), QStringLiteral("input_close_content"));
    registrarTecla(m_sairRa, tr("Sair do RetroArch"), QStringLiteral("input_exit_emulator"));

    // Botão que manda um comando ao jogo; o texto ganha a tecla do RetroArch (registrarTecla).
    auto comandoBotao = [this](const QString &texto, const QString &icone, const QString &chave,
                               const QString &cmd, const QString &aviso) {
        QPushButton *b = botao(texto, icone);
        registrarTecla(b, texto, chave);
        connect(b, &QPushButton::clicked, this, [this, cmd, aviso] { comandoNoJogo(cmd, aviso); });
        m_soComJogo << b;
        return b;
    };
    auto grupo = [](const QString &titulo, const QList<QPushButton *> &botoes) {
        auto *g = new QGroupBox(titulo);
        auto *grade = new QGridLayout(g);
        for (int i = 0; i < botoes.size(); ++i) grade->addWidget(botoes[i], i / 3, i % 3);
        return g;
    };

    lay->addWidget(voltar);
    lay->addWidget(grupo(tr("Jogo"), {
        comandoBotao(tr("Reiniciar o jogo"), QStringLiteral("view-refresh"), QStringLiteral("input_reset"),
                     QStringLiteral("RESET"), tr("Jogo reiniciado.")),
        comandoBotao(tr("Tela cheia / janela"), QStringLiteral("view-fullscreen"), QStringLiteral("input_toggle_fullscreen"),
                     QStringLiteral("FULLSCREEN_TOGGLE"), tr("Tela cheia / janela trocada.")),
        captura,
        comandoBotao(tr("Menu do RetroArch"), QStringLiteral("application-menu"), QStringLiteral("input_menu_toggle"),
                     QStringLiteral("MENU_TOGGLE"), tr("Menu do RetroArch aberto/fechado na janela dele.")),
        fecharJogo,
        m_sairRa,
    }));
    lay->addWidget(grupo(tr("Som"), {
        comandoBotao(tr("Mudo"), QStringLiteral("audio-volume-muted"), QStringLiteral("input_audio_mute"),
                     QStringLiteral("MUTE"), tr("Mudo ligado/desligado.")),
        comandoBotao(tr("Volume +"), QStringLiteral("audio-volume-high"), QStringLiteral("input_volume_up"),
                     QStringLiteral("VOLUME_UP"), tr("Volume do RetroArch aumentado.")),
        comandoBotao(tr("Volume −"), QStringLiteral("audio-volume-low"), QStringLiteral("input_volume_down"),
                     QStringLiteral("VOLUME_DOWN"), tr("Volume do RetroArch diminuído.")),
    }));
    lay->addWidget(grupo(tr("Velocidade"), {
        comandoBotao(tr("Acelerar"), QStringLiteral("media-seek-forward"), QStringLiteral("input_toggle_fast_forward"),
                     QStringLiteral("FAST_FORWARD"), tr("Acelerar ligado/desligado (aperte de novo para voltar ao normal).")),
        comandoBotao(tr("Câmera lenta"), QStringLiteral("media-seek-backward"), QStringLiteral("input_toggle_slowmotion"),
                     QStringLiteral("SLOWMOTION"), tr("Câmera lenta ligada/desligada.")),
        comandoBotao(tr("Pausa"), QStringLiteral("media-playback-pause"), QStringLiteral("input_pause_toggle"),
                     QStringLiteral("PAUSE_TOGGLE"), tr("Pausa ligada/desligada.")),
    }));
    lay->addWidget(grupo(tr("Disco (jogos de vários CDs)"), {
        comandoBotao(tr("Abrir/fechar a bandeja"), QStringLiteral("media-eject"), QStringLiteral("input_disk_eject_toggle"),
                     QStringLiteral("DISK_EJECT_TOGGLE"), tr("Bandeja aberta/fechada.")),
        comandoBotao(tr("Próximo disco"), QStringLiteral("go-next"), QStringLiteral("input_disk_next"),
                     QStringLiteral("DISK_NEXT"), tr("Próximo disco escolhido (feche a bandeja).")),
        comandoBotao(tr("Disco anterior"), QStringLiteral("go-previous"), QStringLiteral("input_disk_prev"),
                     QStringLiteral("DISK_PREV"), tr("Disco anterior escolhido (feche a bandeja).")),
    }));
    lay->addWidget(grupo(tr("Outros"), {
        comandoBotao(tr("Mostrar FPS"), QStringLiteral("view-statistics"), QStringLiteral("input_fps_toggle"),
                     QStringLiteral("FPS_TOGGLE"), tr("Contador de quadros ligado/desligado.")),
        comandoBotao(tr("Liga/desliga o shader"), QStringLiteral("color-management"), QStringLiteral("input_shader_toggle"),
                     QStringLiteral("SHADER_TOGGLE"), tr("Shader ligado/desligado.")),
        m_abrirRa,
    }));
    lay->addStretch(1);

    connect(voltar, &QPushButton::clicked, this, &QWidget::close);
    connect(captura, &QPushButton::clicked, this, [this] {
        Ra::comando(QStringLiteral("SCREENSHOT"));
        m_barra->setText(tr("Captura salva na pasta screenshots do RetroArch."));
    });
    connect(fecharJogo, &QPushButton::clicked, this, [this] {
        Ra::comando(QStringLiteral("CLOSE_CONTENT"));
        QTimer::singleShot(600, this, &Janela::atualizarStatus);
    });
    connect(m_abrirRa, &QPushButton::clicked, this, [this] {
        if (!Ra::abrir()) {
            QMessageBox::warning(this, windowTitle(), tr("Não consegui abrir o RetroArch."));
            return;
        }
        m_barra->setText(tr("Abrindo o RetroArch…"));
        QTimer::singleShot(3000, this, &Janela::atualizarStatus);
    });
    connect(m_sairRa, &QPushButton::clicked, this, [this] {
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const bool ok = Ra::fechar();
        QApplication::restoreOverrideCursor();
        if (!ok) QMessageBox::warning(this, windowTitle(), tr("O RetroArch não fechou. Feche pela janela dele."));
        atualizarStatus();
    });
    return w;
}

void Janela::comandoNoJogo(const QString &cmd, const QString &aviso) {
    Ra::comando(cmd);
    m_barra->setText(aviso);
}

namespace {
/** Tecla do RetroArch ("f2", "h", "escape"…) -> tecla do Qt; vazia se não houver equivalente. */
QKeySequence teclaQt(const QString &ra) {
    if (ra.size() == 1 && ra[0].isLetter()) return QKeySequence(ra.toUpper());
    static const QRegularExpression f(QStringLiteral("^f([1-9]|1[0-2])$"));
    if (auto m = f.match(ra); m.hasMatch()) return QKeySequence(QStringLiteral("F") + m.captured(1));
    if (ra.size() == 4 && ra.startsWith(QLatin1String("num")) && ra[3].isDigit()) return QKeySequence(QString(ra[3]));
    static const QHash<QString, int> outras = {
        {QStringLiteral("escape"), Qt::Key_Escape}, {QStringLiteral("enter"), Qt::Key_Return},
        {QStringLiteral("space"), Qt::Key_Space}, {QStringLiteral("tab"), Qt::Key_Tab},
        {QStringLiteral("backspace"), Qt::Key_Backspace}, {QStringLiteral("home"), Qt::Key_Home},
        {QStringLiteral("end"), Qt::Key_End}, {QStringLiteral("pageup"), Qt::Key_PageUp},
        {QStringLiteral("pagedown"), Qt::Key_PageDown}, {QStringLiteral("insert"), Qt::Key_Insert},
        {QStringLiteral("del"), Qt::Key_Delete}, {QStringLiteral("up"), Qt::Key_Up},
        {QStringLiteral("down"), Qt::Key_Down}, {QStringLiteral("left"), Qt::Key_Left},
        {QStringLiteral("right"), Qt::Key_Right}, {QStringLiteral("pause"), Qt::Key_Pause},
        {QStringLiteral("print_screen"), Qt::Key_Print},
    };
    if (outras.contains(ra)) return QKeySequence(outras[ra]);
    static const QHash<QString, int> numerico = {
        {QStringLiteral("add"), Qt::Key_Plus}, {QStringLiteral("kp_plus"), Qt::Key_Plus},
        {QStringLiteral("subtract"), Qt::Key_Minus}, {QStringLiteral("kp_minus"), Qt::Key_Minus},
        {QStringLiteral("multiply"), Qt::Key_Asterisk}, {QStringLiteral("divide"), Qt::Key_Slash},
    };
    if (numerico.contains(ra)) return QKeySequence(int(Qt::KeypadModifier) | numerico[ra]);
    if (ra == QLatin1String("comma")) return QKeySequence(Qt::Key_Comma);
    if (ra == QLatin1String("period")) return QKeySequence(Qt::Key_Period);
    return {};
}

/** Nome da tecla para o texto do botão ("Num +", "Espaço", "F2"…). */
QString nomeDaTecla(const QString &ra, const QKeySequence &k) {
    static const QHash<QString, QString> nomes = {
        {QStringLiteral("add"), QStringLiteral("Num +")}, {QStringLiteral("kp_plus"), QStringLiteral("Num +")},
        {QStringLiteral("subtract"), QStringLiteral("Num −")}, {QStringLiteral("kp_minus"), QStringLiteral("Num −")},
        {QStringLiteral("multiply"), QStringLiteral("Num *")}, {QStringLiteral("divide"), QStringLiteral("Num /")},
        {QStringLiteral("space"), QStringLiteral("Espaço")}, {QStringLiteral("escape"), QStringLiteral("Esc")},
        {QStringLiteral("comma"), QStringLiteral("vírgula")}, {QStringLiteral("period"), QStringLiteral("ponto")},
        {QStringLiteral("enter"), QStringLiteral("Enter")},
    };
    if (nomes.contains(ra)) return nomes[ra];
    return k.isEmpty() ? ra : k.toString(QKeySequence::NativeText);
}

/** Teclas que o menu usa para navegar (Esc, Enter, setas…) só aparecem no botão, não viram atalho. */
bool podeAcionarNoMenu(const QString &ra) {
    static const QRegularExpression ok(QStringLiteral(
        "^([a-z]|f([1-9]|1[0-2])|num[0-9]|pause|print_screen|add|subtract|kp_plus|kp_minus|multiply|divide|comma|period)$"));
    return ok.match(ra).hasMatch();
}
} // namespace

void Janela::registrarTecla(QPushButton *b, const QString &texto, const QString &chave) {
    m_botoesComTecla << BotaoComTecla{b, texto, chave};
}

void Janela::atualizarTeclas() {
    qDeleteAll(m_teclas);
    m_teclas.clear();
    for (const BotaoComTecla &b : std::as_const(m_botoesComTecla)) {
        const QString ra = Ra::valor(b.chave);
        if (ra.isEmpty() || ra == QLatin1String("nul")) {
            b.botao->setText(tr("%1 (sem tecla)").arg(b.texto));
            continue;
        }
        const QKeySequence k = teclaQt(ra);
        const QString nome = nomeDaTecla(ra, k);
        const bool aciona = !k.isEmpty() && podeAcionarNoMenu(ra);
        b.botao->setText(aciona ? QStringLiteral("%1 (%2)").arg(b.texto, nome)
                                : tr("%1 (%2 no jogo)").arg(b.texto, nome));
        if (!aciona) continue;
        auto *sc = new QShortcut(k, this);
        connect(sc, &QShortcut::activated, b.botao, [bt = b.botao] {
            if (bt->isEnabled()) bt->click();
        });
        m_teclas << sc;
    }
}

// ---------------------------------------------------------------- Carregar

QWidget *Janela::criarPaginaCarregar() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    m_abasCarregar = new QTabWidget;

    auto *abaRecentes = new QWidget;
    auto *lr = new QVBoxLayout(abaRecentes);
    lr->setContentsMargins(0, 0, 0, 0);
    m_recentes = new QListWidget;
    m_recentes->setAlternatingRowColors(true);
    auto *linhaRecentes = new QHBoxLayout;
    auto *tirar = new QPushButton(QIcon::fromTheme(QStringLiteral("list-remove")), tr("Tirar este da lista"));
    auto *apagarTodos = new QPushButton(QIcon::fromTheme(QStringLiteral("edit-clear-history")), tr("Apagar todos os recentes"));
    linhaRecentes->addWidget(tirar);
    linhaRecentes->addStretch(1);
    linhaRecentes->addWidget(apagarTodos);
    lr->addWidget(m_recentes, 1);
    lr->addLayout(linhaRecentes);
    m_abasCarregar->addTab(abaRecentes, tr("Recentes"));
    auto apagarRecentes = [this](const QString &jogo, const QString &core) {
        const QString pergunta = jogo.isEmpty() ? tr("Apagar todos os jogos recentes?")
                                                : tr("Tirar “%1” dos recentes?").arg(nomeJogo(jogo));
        const QString aviso = Ra::processoAberto()
            ? tr("\n\nO RetroArch está aberto: se você abrir outro jogo por dentro dele, ele pode trazer a lista antiga de volta.")
            : QString();
        if (QMessageBox::question(this, windowTitle(), pergunta + aviso) != QMessageBox::Yes) return;
        if (!Ra::apagarHistorico(jogo, core)) QMessageBox::warning(this, windowTitle(), tr("Não consegui gravar a lista de recentes."));
        preencherRecentes();
    };
    connect(tirar, &QPushButton::clicked, this, [=] {
        if (auto *it = m_recentes->currentItem())
            apagarRecentes(it->data(Qt::UserRole).toString(), it->data(Qt::UserRole + 1).toString());
    });
    connect(apagarTodos, &QPushButton::clicked, this, [=] {
        if (m_recentes->count()) apagarRecentes({}, {});
    });
    auto *del = new QShortcut(QKeySequence::Delete, m_recentes, nullptr, nullptr, Qt::WidgetShortcut);
    connect(del, &QShortcut::activated, tirar, &QPushButton::click);

    m_arquivos = new QFileSystemModel(this);
    atualizarFiltrosDeJogos();
    m_arquivos->setNameFilterDisables(false);
    m_arquivos->setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);
    m_arvore = new QTreeView;
    m_arvore->setModel(m_arquivos);

    for (int c = 1; c < m_arquivos->columnCount(); ++c) m_arvore->hideColumn(c);
    m_arvore->setHeaderHidden(true);
    m_abasCarregar->addTab(m_arvore, tr("Pasta de jogos"));
    lay->addWidget(m_abasCarregar, 1);

    auto *linha = new QHBoxLayout;
    m_cores = new QComboBox;
    m_cores->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    auto *jogarBt = botao(tr("Jogar"), QStringLiteral("media-playback-start"));
    jogarBt->setDefault(true);
    linha->addWidget(new QLabel(tr("Core:")));
    linha->addWidget(m_cores, 1);
    linha->addWidget(jogarBt);
    lay->addLayout(linha);
    m_rotuloPasta = new QLabel;
    lay->addWidget(m_rotuloPasta);
    mostrarPastaDeJogos();

    auto selecionouRecente = [this] {
        auto *it = m_recentes->currentItem();
        if (it) escolherCores(it->data(Qt::UserRole).toString(), it->data(Qt::UserRole + 1).toString());
    };
    auto selecionouArquivo = [this] {
        const QString c = m_arquivos->filePath(m_arvore->currentIndex());
        if (QFileInfo(c).isFile()) escolherCores(c);
    };
    auto jogarEscolhido = [this] {
        if (m_jogoEscolhido.isEmpty() || m_cores->currentIndex() < 0) return;
        jogar(m_jogoEscolhido, m_cores->currentData().toString());
    };
    connect(m_recentes, &QListWidget::currentRowChanged, this, selecionouRecente);
    connect(m_abasCarregar, &QTabWidget::currentChanged, this, [=](int i) { i == 0 ? selecionouRecente() : selecionouArquivo(); });
    connect(m_arvore->selectionModel(), &QItemSelectionModel::currentChanged, this, selecionouArquivo);
    connect(m_recentes, &QListWidget::itemActivated, this, jogarEscolhido);
    connect(m_arvore, &QTreeView::activated, this, [=](const QModelIndex &i) {
        if (QFileInfo(m_arquivos->filePath(i)).isFile()) jogarEscolhido();
    });
    connect(jogarBt, &QPushButton::clicked, this, jogarEscolhido);

    preencherRecentes();
    return w;
}

/** Extensões de todos os núcleos instalados (e .zip/.7z) para a aba "Pasta de jogos". */
void Janela::atualizarFiltrosDeJogos() {
    QStringList filtros{QStringLiteral("*.zip"), QStringLiteral("*.7z")};
    for (const Core &c : Ra::cores())
        for (const QString &e : c.extensoes)
            if (!filtros.contains(QStringLiteral("*.") + e)) filtros << QStringLiteral("*.") + e;
    m_arquivos->setNameFilters(filtros);
}

QString Janela::pastaDeJogos() const {
    const QString p = Ra::paraHost(Ra::valor(QStringLiteral("rgui_browser_directory")));
    return p.isEmpty() || p == QLatin1String("default") || !QDir(p).exists() ? QDir::homePath() : p;
}

void Janela::mostrarPastaDeJogos() {
    const QString raiz = pastaDeJogos();
    m_arvore->setRootIndex(m_arquivos->setRootPath(raiz));
    m_rotuloPasta->setText(tr("Pasta de jogos: %1 (muda em Opções)").arg(raiz));
}

void Janela::preencherRecentes() {
    m_recentes->clear();
    const QList<ItemHistorico> hist = Ra::historico();
    for (const ItemHistorico &h : hist) {
        auto *it = new QListWidgetItem(QStringLiteral("%1\n    %2").arg(nomeJogo(h.jogo), h.nomeCore), m_recentes);
        it->setData(Qt::UserRole, h.jogo);
        it->setData(Qt::UserRole + 1, h.core);
        it->setToolTip(h.jogo);
    }
    if (m_recentes->count()) m_recentes->setCurrentRow(0);
}

void Janela::escolherCores(const QString &jogo, const QString &corePreferido) {
    m_jogoEscolhido = jogo;
    m_cores->clear();
    const QList<Core> todos = Ra::cores();
    const QString ext = Ra::extensaoDoJogo(jogo);
    // Núcleos que aceitam a extensão; os sem .info (ex.: supermodel no flatpak) entram também,
    // mas só se algum núcleo conhecido aceitar — senão a lista ficaria só com eles.
    const auto queAceitam = [&todos](const QString &e) {
        QList<Core> l;
        bool algum = false;
        for (const Core &c : todos)
            if (c.extensoes.contains(e)) { l << c; algum = true; }
            else if (c.extensoes.isEmpty()) l << c;
        return algum ? l : QList<Core>{};
    };
    QList<Core> servem = queAceitam(ext);
    // Arcade (Neo Geo, FBNeo, MAME): dentro do zip vêm .rom/.c1…; quem abre é o núcleo que aceita o próprio .zip
    const QString extDeFora = QFileInfo(jogo).suffix().toLower();
    if (servem.isEmpty() && extDeFora != ext) servem = queAceitam(extDeFora);
    if (servem.isEmpty()) servem = todos;
    QString preferido = corePreferido;
    if (preferido.isEmpty())
        preferido = QSettings().value(QStringLiteral("cores/") + QFileInfo(jogo).absolutePath()).toString();
    for (const Core &c : std::as_const(servem)) {
        m_cores->addItem(c.exibicao, c.arquivo);
        if (!preferido.isEmpty() && QFileInfo(c.arquivo).fileName() == QFileInfo(preferido).fileName())
            m_cores->setCurrentIndex(m_cores->count() - 1);
    }
}

void Janela::jogar(const QString &jogo, const QString &core, int slotParaCarregar, const QStringList &extras) {
    if (Ra::processoAberto()) {
        if (m_status.temJogo()) {
            const auto r = QMessageBox::question(this, windowTitle(),
                tr("Fechar “%1” para abrir o outro jogo?\nO ponto em que você está fica no save automático.").arg(m_status.jogo));
            if (r != QMessageBox::Yes) return;
        }
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const bool ok = Ra::fechar();
        QApplication::restoreOverrideCursor();
        if (!ok) {
            QMessageBox::warning(this, windowTitle(), tr("O RetroArch não fechou. Feche pela janela dele e tente de novo."));
            return;
        }
    }
    QSettings().setValue(QStringLiteral("cores/") + QFileInfo(jogo).absolutePath(), core);
    if (!Ra::abrir(core, jogo, extras)) {
        QMessageBox::warning(this, windowTitle(), tr("Não consegui abrir o RetroArch."));
        return;
    }
    m_barra->setText(tr("Abrindo %1…").arg(nomeJogo(jogo)));
    if (slotParaCarregar < -1) {
        QTimer::singleShot(3000, this, [this] {
            atualizarStatus();
            preencherRecentes();
        });
        return;
    }
    // Espera o jogo começar para carregar o slot.
    auto *espera = new QTimer(this);
    auto inicio = QDateTime::currentMSecsSinceEpoch();
    connect(espera, &QTimer::timeout, this, [=] {
        const bool pronto = Ra::status().temJogo();
        if (pronto) {
            QThread::msleep(800);
            Ra::carregarSlot(Ra::arquivoSlot(Ra::pastaSaves(Ra::coreDoArquivo(core), jogo), nomeJogo(jogo), slotParaCarregar));
        }
        if (pronto || QDateTime::currentMSecsSinceEpoch() - inicio > 30000) {
            espera->stop();
            espera->deleteLater();
            atualizarStatus();
            atualizarSlots();
        }
    });
    espera->start(500);
}

void Janela::reabrirJogo() {
    QString jogo;
    Core core;
    if (jogoAtual(jogo, core)) jogar(jogo, core.arquivo);
}

// ---------------------------------------------------------------- Saves

QWidget *Janela::criarPaginaSaves() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);
    m_savesJogo = new QLabel;
    m_savesJogo->setWordWrap(true);
    lay->addWidget(m_savesJogo);

    m_slots = new QListWidget;
    m_slots->setViewMode(QListView::IconMode);
    m_slots->setIconSize(QSize(176, 132));
    m_slots->setGridSize(QSize(196, 180));
    m_slots->setResizeMode(QListView::Adjust);
    m_slots->setMovement(QListView::Static);
    m_slots->setWordWrap(true);
    lay->addWidget(m_slots, 1);

    auto *linha = new QHBoxLayout;
    m_salvar = botao(tr("Salvar neste slot"), QStringLiteral("document-save"));
    m_carregar = botao(tr("Carregar este slot"), QStringLiteral("document-open"));
    registrarTecla(m_salvar, tr("Salvar neste slot"), QStringLiteral("input_save_state"));
    registrarTecla(m_carregar, tr("Carregar este slot"), QStringLiteral("input_load_state"));
    m_apagar = botao(tr("Apagar"), QStringLiteral("edit-delete"));
    m_apagar->setToolTip(tr("Apaga o save escolhido (também o automático)."));
    auto *apagarTodos = botao(tr("Apagar todos os saves…"), QStringLiteral("edit-clear-all"));
    apagarTodos->setToolTip(tr("Apaga todos os saves deste jogo neste núcleo: os slots e o automático."));
    linha->addWidget(m_salvar);
    linha->addWidget(m_carregar);
    linha->addStretch(1);
    linha->addWidget(m_apagar);
    linha->addWidget(apagarTodos);
    lay->addLayout(linha);

    auto slotEscolhido = [this]() -> int {
        auto *it = m_slots->currentItem();
        return it ? it->data(Qt::UserRole).toInt() : -2;
    };
    connect(m_slots, &QListWidget::currentRowChanged, this, [=] {
        const int s = slotEscolhido();
        const bool existe = s > -2 && QFileInfo::exists(m_slots->currentItem()->data(Qt::UserRole + 1).toString());
        m_salvar->setEnabled(m_status.temJogo() && s >= 0);
        m_carregar->setEnabled(existe);
        m_apagar->setEnabled(existe);
    });
    connect(m_salvar, &QPushButton::clicked, this, [=] {
        const int s = slotEscolhido();
        if (s < 0 || !m_status.temJogo()) return;
        if (QFileInfo::exists(m_slots->currentItem()->data(Qt::UserRole + 1).toString())
            && QMessageBox::question(this, windowTitle(), tr("Gravar por cima do slot %1?").arg(s)) != QMessageBox::Yes)
            return;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        const bool ok = Ra::salvarNoSlot(m_slots->currentItem()->data(Qt::UserRole + 1).toString());
        QApplication::restoreOverrideCursor();
        const QFileInfo salvo(m_slots->currentItem()->data(Qt::UserRole + 1).toString());
        const bool gravou = salvo.exists() && salvo.lastModified().secsTo(QDateTime::currentDateTime()) < 30;
        m_barra->setText(ok ? tr("Salvo no slot %1; agora é o slot atual do RetroArch.").arg(s)
                         : gravou ? tr("Salvo no slot %1, mas não consegui conferir o slot atual do RetroArch.").arg(s)
                                  : tr("O RetroArch não respondeu; o save não foi feito."));
        QTimer::singleShot(900, this, &Janela::atualizarSlots);
    });
    connect(m_carregar, &QPushButton::clicked, this, [=] {
        const int s = slotEscolhido();
        if (s < -1) return;
        if (m_status.temJogo()) {
            QApplication::setOverrideCursor(Qt::WaitCursor);
            const bool ok = Ra::carregarSlot(m_slots->currentItem()->data(Qt::UserRole + 1).toString());
            QApplication::restoreOverrideCursor();
            m_barra->setText(ok ? tr("Slot %1 carregado; agora é o slot atual do RetroArch.").arg(s)
                                : tr("Slot %1 carregado, mas não consegui conferir o slot atual do RetroArch.").arg(s));
            QTimer::singleShot(600, this, &Janela::atualizarSlots);
            return;
        }
        QString jogo;
        Core core;
        if (jogoAtual(jogo, core)) jogar(jogo, core.arquivo, s);
    });
    connect(m_slots, &QListWidget::itemActivated, m_carregar, &QPushButton::click);
    // Com o jogo aberto, o RetroArch grava o save automático de novo quando o jogo fecha.
    const auto avisoAutomatico = [this] {
        return m_status.temJogo() && Ra::valor(QStringLiteral("savestate_auto_save")) == QLatin1String("true")
            ? tr("\n\nO jogo está aberto: ao fechar, o RetroArch grava um save automático novo. "
                 "Para começar do zero, feche o jogo e apague depois.")
            : QString();
    };
    connect(m_apagar, &QPushButton::clicked, this, [=] {
        const int s = slotEscolhido();
        if (s < -1) return;
        const QString pergunta = s < 0 ? tr("Apagar o save automático? O jogo vai abrir do começo.") + avisoAutomatico()
                                       : tr("Apagar o save do slot %1?").arg(s);
        if (QMessageBox::question(this, windowTitle(), pergunta) != QMessageBox::Yes) return;
        const QString arq = m_slots->currentItem()->data(Qt::UserRole + 1).toString();
        QFile::remove(arq);
        QFile::remove(arq + QStringLiteral(".png"));
        atualizarSlots();
    });
    connect(apagarTodos, &QPushButton::clicked, this, [=] {
        QStringList arquivos;
        for (int i = 0; i < m_slots->count(); ++i) {
            const QString arq = m_slots->item(i)->data(Qt::UserRole + 1).toString();
            if (QFileInfo::exists(arq)) arquivos << arq;
        }
        if (arquivos.isEmpty()) {
            QMessageBox::information(this, windowTitle(), tr("Este jogo não tem saves."));
            return;
        }
        if (QMessageBox::question(this, windowTitle(),
                                  tr("Apagar todos os %n save(s) deste jogo (slots e automático)? Não dá para desfazer.", "",
                                     int(arquivos.size()))
                                      + avisoAutomatico())
            != QMessageBox::Yes)
            return;
        for (const QString &arq : std::as_const(arquivos)) {
            QFile::remove(arq);
            QFile::remove(arq + QStringLiteral(".png"));
        }
        atualizarSlots();
    });
    return w;
}

void Janela::atualizarSlots() {
    const int antes = m_slots->currentRow();
    m_slots->clear();
    QString jogo;
    Core core;
    if (!jogoAtual(jogo, core)) {
        m_savesJogo->setText(tr("Nenhum jogo aberto nem no histórico."));
        m_salvar->setEnabled(false);
        m_carregar->setEnabled(false);
        m_apagar->setEnabled(false);
        return;
    }
    const QString pasta = Ra::pastaSaves(core, jogo);
    const QString nome = nomeJogo(jogo);
    m_savesJogo->setText(m_status.temJogo()
        ? tr("<b>%1</b> (%2)").arg(nome.toHtmlEscaped(), core.exibicao.toHtmlEscaped())
        : tr("<b>%1</b> (%2) — o jogo não está aberto: “Carregar” abre o jogo e carrega o slot.")
              .arg(nome.toHtmlEscaped(), core.exibicao.toHtmlEscaped()));

    // Slots 0–9 sempre; acima disso, só os que existem.
    QList<int> numeros{-1};
    for (int i = 0; i <= 9; ++i) numeros << i;
    const QStringList extras = QDir(pasta).entryList({nome + QStringLiteral(".state*")}, QDir::Files);
    static const QRegularExpression num(QStringLiteral(R"(\.state(\d+)$)"));
    for (const QString &e : extras) {
        auto m = num.match(e);
        if (m.hasMatch() && m.captured(1).toInt() > 9) numeros << m.captured(1).toInt();
    }
    std::sort(numeros.begin() + 1, numeros.end());

    const QSize tam = m_slots->iconSize();
    for (int s : std::as_const(numeros)) {
        const QString arq = Ra::arquivoSlot(pasta, nome, s);
        const QFileInfo fi(arq);
        if (s < 0 && !fi.exists()) continue;
        const QString titulo = s < 0 ? tr("Automático") : tr("Slot %1").arg(s);
        const QString quando = fi.exists() ? QLocale().toString(fi.lastModified(), QLocale::ShortFormat) : tr("vazio");
        auto *it = new QListWidgetItem(QIcon(miniatura(arq + QStringLiteral(".png"), tam, tr("vazio"))),
                                       QStringLiteral("%1\n%2").arg(titulo, quando), m_slots);
        it->setData(Qt::UserRole, s);
        it->setData(Qt::UserRole + 1, arq);
    }
    int linha = antes >= 0 && antes < m_slots->count() ? antes : -1;
    for (int i = 0; linha < 0 && i < m_slots->count(); ++i)
        if (m_slots->item(i)->data(Qt::UserRole).toInt() == 0) linha = i;   // começa no slot 0
    m_slots->setCurrentRow(qMax(linha, 0));
}

// ---------------------------------------------------------------- Filtros

QWidget *Janela::criarPaginaFiltros() {
    auto *abas = new QTabWidget;

    auto *ws = new QWidget;
    auto *ls = new QVBoxLayout(ws);
    m_shaderAtual = new QLabel;
    m_shaderAtual->setWordWrap(true);
    m_buscaShader = new QLineEdit;
    m_buscaShader->setPlaceholderText(tr("Procurar (ex.: crt, scanline, xbr)…"));
    m_buscaShader->setClearButtonEnabled(true);
    m_shaders = new QTreeWidget;
    m_shaders->setHeaderHidden(true);
    auto *usarShader = botao(tr("Usar este shader"), QStringLiteral("dialog-ok-apply"));
    m_favShader = botao(tr("Favoritar"), QStringLiteral("starred-symbolic"));
    ls->addWidget(m_shaderAtual);
    ls->addWidget(m_buscaShader);
    ls->addWidget(m_shaders, 1);
    auto *nota = new QLabel(tr("O shader muda na hora, se houver jogo aberto, e fica valendo para todos os jogos."));
    nota->setWordWrap(true);
    ls->addWidget(nota);
    auto *linhaS = new QHBoxLayout;
    linhaS->addWidget(m_favShader);
    linhaS->addStretch(1);
    linhaS->addWidget(usarShader);
    ls->addLayout(linhaS);
    abas->addTab(ws, tr("Shaders"));

    auto *wf = new QWidget;
    auto *lf = new QVBoxLayout(wf);
    m_filtroAtual = new QLabel;
    m_filtroAtual->setWordWrap(true);
    m_filtros = new QListWidget;
    auto *usarFiltro = botao(tr("Usar este filtro"), QStringLiteral("dialog-ok-apply"));
    m_favFiltro = botao(tr("Favoritar"), QStringLiteral("starred-symbolic"));
    lf->addWidget(m_filtroAtual);
    lf->addWidget(m_filtros, 1);
    auto *notaF = new QLabel(tr("Filtros de vídeo (CPU) só mudam quando o jogo é aberto de novo."));
    notaF->setWordWrap(true);
    lf->addWidget(notaF);
    auto *linhaF = new QHBoxLayout;
    linhaF->addWidget(m_favFiltro);
    linhaF->addStretch(1);
    linhaF->addWidget(usarFiltro);
    lf->addLayout(linhaF);
    abas->addTab(wf, tr("Filtros de vídeo"));

    connect(m_buscaShader, &QLineEdit::textChanged, this, [this](const QString &t) {
        for (int i = 0; i < m_shaders->topLevelItemCount(); ++i) {
            QTreeWidgetItem *grupo = m_shaders->topLevelItem(i);
            int visiveis = 0;
            const bool grupoCasa = grupo->text(0).contains(t, Qt::CaseInsensitive);
            for (int j = 0; j < grupo->childCount(); ++j) {
                const bool v = t.isEmpty() || grupoCasa || grupo->child(j)->text(0).contains(t, Qt::CaseInsensitive);
                grupo->child(j)->setHidden(!v);
                visiveis += v;
            }
            grupo->setHidden(grupo->childCount() ? visiveis == 0 : !(t.isEmpty() || grupoCasa));
            const bool favoritos = grupo->data(0, Qt::UserRole + 2).toBool();   // fica aberto sem busca
            grupo->setExpanded(t.isEmpty() ? favoritos : visiveis > 0);
        }
    });
    auto aplicarShader = [this] {
        auto *it = m_shaders->currentItem();
        if (!it || (it->childCount() && it->data(0, Qt::UserRole).isNull())) return;
        const QString nome = it->text(0);
        Ra::definirShader(it->data(0, Qt::UserRole).toString());
        m_barra->setText(tr("Shader: %1").arg(nome));
        // Não refaz a lista: a seleção e as pastas abertas ficam como estão para testar o próximo.
        marcarShaderAtual();
    };
    connect(usarShader, &QPushButton::clicked, this, aplicarShader);
    connect(m_shaders, &QTreeWidget::itemActivated, this, [=](QTreeWidgetItem *it) {
        if (!it->childCount()) aplicarShader();
    });
    auto aplicarFiltro = [this] {
        auto *it = m_filtros->currentItem();
        if (!it) return;
        const QString f = it->data(Qt::UserRole).toString();
        Ra::definir({{QStringLiteral("video_filter"), f.isEmpty() ? QString() : Ra::paraFlatpak(f)}});
        marcarFiltroAtual();   // sem refazer a lista: a seleção e a rolagem ficam
        marcarShaderAtual();   // o aviso de filtro ligado, na aba Shaders
        if (m_status.temJogo()
            && QMessageBox::question(this, windowTitle(), tr("Reabrir o jogo agora para usar o filtro?\n"
                                                             "O ponto em que você está fica no save automático."))
                   == QMessageBox::Yes)
            reabrirJogo();
    };
    connect(usarFiltro, &QPushButton::clicked, this, aplicarFiltro);
    connect(m_filtros, &QListWidget::itemActivated, this, aplicarFiltro);

    // Favoritos: shaders pelo caminho dentro da pasta de shaders ("crt/crt-geom.glslp"),
    // filtros pelo nome do arquivo — assim valem mesmo se o flatpak for atualizado.
    auto alternarFavorito = [this](const QString &lista, const QString &chave) {
        if (chave.isEmpty()) return;
        QSettings conf;
        QStringList favs = conf.value(lista).toStringList();
        if (!favs.removeAll(chave)) favs << chave;
        conf.setValue(lista, favs);
    };
    connect(m_favShader, &QPushButton::clicked, this, [=] {
        auto *it = m_shaders->currentItem();
        if (!it) return;
        alternarFavorito(QStringLiteral("favoritos/shaders"), it->data(0, Qt::UserRole + 1).toString());
        QTimer::singleShot(0, this, &Janela::preencherShaders);
    });
    connect(m_favFiltro, &QPushButton::clicked, this, [=] {
        auto *it = m_filtros->currentItem();
        if (!it) return;
        alternarFavorito(QStringLiteral("favoritos/filtros"), QFileInfo(it->data(Qt::UserRole).toString()).fileName());
        QTimer::singleShot(0, this, &Janela::preencherFiltros);
    });
    connect(m_shaders, &QTreeWidget::currentItemChanged, this, &Janela::atualizarBotoesFavorito);
    connect(m_filtros, &QListWidget::currentRowChanged, this, &Janela::atualizarBotoesFavorito);

    preencherShaders();
    preencherFiltros();
    return abas;
}

void Janela::marcarShaderAtual() {
    const QString atual = Ra::shaderAtual();
    QString texto = tr("Atual: <b>%1</b> (em negrito na lista)")
                        .arg(atual.isEmpty() ? tr("nenhum") : QFileInfo(atual).completeBaseName());
    // O filtro de vídeo (CPU) soma com o shader: avisa aqui para não parecer que o shader não saiu.
    const QString filtro = Ra::filtroAtual();
    if (!filtro.isEmpty())
        texto += tr("<br>Também há um filtro de vídeo ligado: <b>%1</b> (aba “Filtros de vídeo”; muda ao reabrir o jogo).")
                     .arg(QFileInfo(filtro).completeBaseName().replace(QLatin1Char('_'), QLatin1Char(' ')).toHtmlEscaped());
    m_shaderAtual->setText(texto);
    const QString canonico = atual.isEmpty() ? QString() : QFileInfo(atual).canonicalFilePath();
    for (QTreeWidgetItemIterator it(m_shaders); *it; ++it) {
        const QVariant d = (*it)->data(0, Qt::UserRole);
        if (!d.isValid()) continue;   // pasta
        const QString f = d.toString();
        const bool emUso = f.isEmpty() ? atual.isEmpty() : !canonico.isEmpty() && QFileInfo(f).canonicalFilePath() == canonico;
        QFont fonte = (*it)->font(0);
        if (fonte.bold() == emUso) continue;
        fonte.setBold(emUso);
        (*it)->setFont(0, fonte);
    }
}

void Janela::preencherShaders() {
    // Guarda as pastas abertas e a rolagem para refazer a lista sem perder o lugar.
    const bool primeiraVez = m_shaders->topLevelItemCount() == 0;
    QSet<QString> abertas;
    for (int i = 0; i < m_shaders->topLevelItemCount(); ++i)
        if (m_shaders->topLevelItem(i)->isExpanded()) abertas.insert(m_shaders->topLevelItem(i)->text(0));
    const int rolagem = m_shaders->verticalScrollBar()->value();
    const QStringList favs = QSettings().value(QStringLiteral("favoritos/shaders")).toStringList();
    const QString selecionado = m_shaders->currentItem() ? m_shaders->currentItem()->data(0, Qt::UserRole).toString()
                                                         : QStringLiteral("-");
    const bool selecionadoNosFavoritos = m_shaders->currentItem() && m_shaders->currentItem()->parent()
                                         && m_shaders->currentItem()->parent()->data(0, Qt::UserRole + 2).toBool();
    m_shaders->clear();

    auto *grupoFav = new QTreeWidgetItem(m_shaders, {tr("★ Favoritos")});
    grupoFav->setData(0, Qt::UserRole + 2, true);
    auto *nenhum = new QTreeWidgetItem(m_shaders, {tr("Nenhum (imagem pura)")});
    nenhum->setData(0, Qt::UserRole, QString());
    QTreeWidgetItem *escolher = selecionado.isEmpty() ? nenhum : nullptr;
    QMap<QString, QTreeWidgetItem *> favoritos;   // chave -> item no grupo, em ordem alfabética
    const QString ext = QStringLiteral("*.") + Ra::extensaoShader();
    for (const QString &raiz : Ra::pastasShaders()) {
        QMap<QString, QStringList> grupos;
        QDirIterator it(raiz, {ext}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString f = it.next();
            grupos[QDir(raiz).relativeFilePath(QFileInfo(f).absolutePath())] << f;
        }
        for (auto g = grupos.begin(); g != grupos.end(); ++g) {
            QStringList arqs = g.value();
            arqs.sort(Qt::CaseInsensitive);
            QTreeWidgetItem *pai = nullptr;
            if (g.key() != QLatin1String(".")) pai = new QTreeWidgetItem(m_shaders, {g.key()});
            for (const QString &f : std::as_const(arqs)) {
                const QString chave = QDir(raiz).relativeFilePath(f);
                const bool fav = favs.contains(chave);
                const QString texto = (fav ? QStringLiteral("★ ") : QString()) + QFileInfo(f).completeBaseName();
                auto *item = pai ? new QTreeWidgetItem(pai, {texto}) : new QTreeWidgetItem(m_shaders, {texto});
                item->setData(0, Qt::UserRole, f);
                item->setData(0, Qt::UserRole + 1, chave);
                item->setToolTip(0, f);
                if (fav && !favoritos.contains(chave)) {
                    auto *copia = new QTreeWidgetItem({QStringLiteral("★ %1 (%2)").arg(QFileInfo(f).completeBaseName(), g.key())});
                    copia->setData(0, Qt::UserRole, f);
                    copia->setData(0, Qt::UserRole + 1, chave);
                    copia->setToolTip(0, f);
                    favoritos.insert(QFileInfo(f).completeBaseName().toLower() + chave, copia);
                    if (f == selecionado && selecionadoNosFavoritos) escolher = copia;
                }
                if (f == selecionado && !selecionadoNosFavoritos) escolher = item;
            }
        }
    }
    for (QTreeWidgetItem *c : std::as_const(favoritos)) grupoFav->addChild(c);
    if (favoritos.isEmpty()) {
        auto *vazio = new QTreeWidgetItem(grupoFav, {tr("(nenhum — escolha um shader e clique em Favoritar)")});
        vazio->setFlags(Qt::ItemIsEnabled);
    }
    grupoFav->setExpanded(true);
    if (escolher) m_shaders->setCurrentItem(escolher);
    emit m_buscaShader->textChanged(m_buscaShader->text());
    if (!primeiraVez && m_buscaShader->text().isEmpty())
        for (int i = 0; i < m_shaders->topLevelItemCount(); ++i)
            m_shaders->topLevelItem(i)->setExpanded(abertas.contains(m_shaders->topLevelItem(i)->text(0)));
    if (escolher && escolher->parent()) escolher->parent()->setExpanded(true);
    if (primeiraVez) {
        if (escolher) m_shaders->scrollToItem(escolher);
    } else {
        m_shaders->verticalScrollBar()->setValue(rolagem);
    }
    marcarShaderAtual();
    atualizarBotoesFavorito();
}

void Janela::atualizarBotoesFavorito() {
    auto *s = m_shaders->currentItem();
    const QString chaveS = s ? s->data(0, Qt::UserRole + 1).toString() : QString();
    const QStringList favS = QSettings().value(QStringLiteral("favoritos/shaders")).toStringList();
    m_favShader->setEnabled(!chaveS.isEmpty());
    m_favShader->setText(favS.contains(chaveS) ? tr("Tirar dos favoritos") : tr("Favoritar"));

    auto *f = m_filtros->currentItem();
    const QString chaveF = f ? QFileInfo(f->data(Qt::UserRole).toString()).fileName() : QString();
    const QStringList favF = QSettings().value(QStringLiteral("favoritos/filtros")).toStringList();
    m_favFiltro->setEnabled(!chaveF.isEmpty());
    m_favFiltro->setText(favF.contains(chaveF) ? tr("Tirar dos favoritos") : tr("Favoritar"));
}

void Janela::marcarFiltroAtual() {
    const QString atual = Ra::filtroAtual();
    m_filtroAtual->setText(tr("Atual: <b>%1</b> (em negrito na lista)")
                               .arg(atual.isEmpty() ? tr("nenhum") : QFileInfo(atual).completeBaseName()));
    const QString canonico = atual.isEmpty() ? QString() : QFileInfo(atual).canonicalFilePath();
    for (int i = 0; i < m_filtros->count(); ++i) {
        QListWidgetItem *it = m_filtros->item(i);
        const QString f = it->data(Qt::UserRole).toString();
        const bool emUso = f.isEmpty() ? atual.isEmpty() : !canonico.isEmpty() && QFileInfo(f).canonicalFilePath() == canonico;
        QFont fonte = it->font();
        fonte.setBold(emUso);
        it->setFont(fonte);
    }
}

void Janela::preencherFiltros() {
    const int rolagem = m_filtros->verticalScrollBar()->value();
    const bool primeiraVez = m_filtros->count() == 0;
    const QString selecionado = m_filtros->currentItem() ? m_filtros->currentItem()->data(Qt::UserRole).toString()
                                                         : QStringLiteral("-");
    const QStringList favs = QSettings().value(QStringLiteral("favoritos/filtros")).toStringList();
    m_filtros->clear();
    auto *nenhum = new QListWidgetItem(tr("Nenhum"), m_filtros);
    nenhum->setData(Qt::UserRole, QString());
    const QDir pasta(Ra::pastaFiltros());
    QStringList arquivos = pasta.entryList({QStringLiteral("*.filt")}, QDir::Files, QDir::Name | QDir::IgnoreCase);
    // Favoritos primeiro, com estrela.
    std::stable_sort(arquivos.begin(), arquivos.end(), [&](const QString &a, const QString &b) {
        return favs.contains(a) && !favs.contains(b);
    });
    for (const QString &f : std::as_const(arquivos)) {
        const QString nome = QFileInfo(f).completeBaseName().replace(QLatin1Char('_'), QLatin1Char(' '));
        auto *it = new QListWidgetItem((favs.contains(f) ? QStringLiteral("★ ") : QString()) + nome, m_filtros);
        it->setData(Qt::UserRole, pasta.filePath(f));
    }
    int linha = 0;
    for (int i = 0; i < m_filtros->count(); ++i)
        if (m_filtros->item(i)->data(Qt::UserRole).toString() == selecionado) linha = i;
    m_filtros->setCurrentRow(linha);
    if (!primeiraVez) m_filtros->verticalScrollBar()->setValue(rolagem);
    marcarFiltroAtual();
    atualizarBotoesFavorito();
}

// ---------------------------------------------------------------- Opções

QWidget *Janela::criarPaginaOpcoes() {
    auto *w = new QWidget;
    auto *lay = new QVBoxLayout(w);

    auto *gj = new QGroupBox(tr("Pasta de jogos"));
    auto *lj = new QHBoxLayout(gj);
    auto *pastaJogos = new QLineEdit(pastaDeJogos());
    auto *escolherJogos = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open-folder")), tr("Escolher…"));
    auto *aplicarJogos = new QPushButton(QIcon::fromTheme(QStringLiteral("dialog-ok-apply")), tr("Aplicar"));
    lj->addWidget(pastaJogos, 1);
    lj->addWidget(escolherJogos);
    lj->addWidget(aplicarJogos);
    lay->addWidget(gj);
    connect(escolherJogos, &QPushButton::clicked, this, [=] {
        const QString d = QFileDialog::getExistingDirectory(this, tr("Pasta de jogos"), pastaJogos->text());
        if (!d.isEmpty()) pastaJogos->setText(d);
    });
    connect(aplicarJogos, &QPushButton::clicked, this, [=] {
        const QString d = QDir::cleanPath(pastaJogos->text().trimmed());
        if (d.isEmpty() || !QDir(d).exists()) {
            QMessageBox::warning(this, windowTitle(), tr("A pasta “%1” não existe.").arg(d));
            return;
        }
        // É a mesma configuração do RetroArch (Configurações → Diretórios → Navegador de arquivos).
        Ra::definir({{QStringLiteral("rgui_browser_directory"), d}});
        pastaJogos->setText(d);
        mostrarPastaDeJogos();
        m_barra->setText(tr("Pasta de jogos: %1").arg(d));
    });

    auto *gr = new QGroupBox(tr("RetroArch"));
    auto *fr = new QFormLayout(gr);
    auto *versao = new QComboBox;
    versao->addItem(tr("Flatpak (org.libretro.RetroArch)%1").arg(Ra::flatpakInstalado() ? QString() : tr(" — não instalado")),
                    QStringLiteral("flatpak"));
    versao->addItem(tr("Do sistema, ex.: o do Debian (comando retroarch)%1").arg(Ra::sistemaInstalado() ? QString() : tr(" — não instalado")),
                    QStringLiteral("sistema"));
    versao->setCurrentIndex(Ra::usaFlatpak() ? 0 : 1);
    auto *pasta = new QLineEdit(QSettings().value(QStringLiteral("pastaConfig")).toString());
    pasta->setPlaceholderText(Ra::pastaConfigPadrao(Ra::usaFlatpak()));
    pasta->setClearButtonEnabled(true);
    auto *escolher = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open-folder")), tr("Escolher…"));
    auto *linhaPasta = new QHBoxLayout;
    linhaPasta->addWidget(pasta, 1);
    linhaPasta->addWidget(escolher);
    auto *aplicar = new QPushButton(QIcon::fromTheme(QStringLiteral("dialog-ok-apply")), tr("Aplicar e reabrir o menu"));
    auto *notaRa = new QLabel(tr("A pasta de configurações é a que tem o retroarch.cfg; em branco = a padrão da versão. "
                                 "O menu abre o RetroArch com essa configuração (--config). "
                                 "O do Debian só tem os cores empacotados pelo Debian (Genesis Plus GX sim; "
                                 "PicoDrive, BlastEm, Flycast, Yabause não) e não baixa cores."));
    notaRa->setWordWrap(true);
    fr->addRow(tr("Versão:"), versao);
    fr->addRow(tr("Configurações:"), linhaPasta);
    fr->addRow(notaRa);
    fr->addRow(QString(), aplicar);
    lay->addWidget(gr);
    connect(versao, &QComboBox::currentIndexChanged, this, [=] {
        pasta->setPlaceholderText(Ra::pastaConfigPadrao(versao->currentData() == QLatin1String("flatpak")));
    });
    connect(escolher, &QPushButton::clicked, this, [=] {
        const QString inicio = pasta->text().isEmpty() ? pasta->placeholderText() : pasta->text();
        const QString d = QFileDialog::getExistingDirectory(this, tr("Pasta de configurações do RetroArch"), inicio);
        if (!d.isEmpty()) pasta->setText(d);
    });
    connect(aplicar, &QPushButton::clicked, this, [=] {
        const QString d = QDir::cleanPath(pasta->text().trimmed());
        if (!pasta->text().trimmed().isEmpty() && !QFileInfo::exists(d + QStringLiteral("/retroarch.cfg"))
            && QMessageBox::question(this, windowTitle(), tr("Não há retroarch.cfg em %1. Usar assim mesmo?\n"
                                                             "O RetroArch cria um ao sair.").arg(d)) != QMessageBox::Yes)
            return;
        QSettings conf;
        conf.setValue(QStringLiteral("instalacao"), versao->currentData());
        conf.setValue(QStringLiteral("pastaConfig"), pasta->text().trimmed().isEmpty() ? QString() : d);
        conf.sync();
        QProcess::startDetached(QApplication::applicationFilePath(), {});
        QApplication::quit();
    });

    auto *ga = new QGroupBox(tr("Atalho global para abrir/fechar este menu"));
    auto *la = new QHBoxLayout(ga);
    m_atalho = new QKeySequenceEdit(Atalho::atual());
    m_atalho->setMaximumSequenceLength(1);
    auto *definirAt = new QPushButton(tr("Definir"));
    auto *removerAt = new QPushButton(tr("Remover"));
    la->addWidget(m_atalho, 1);
    la->addWidget(definirAt);
    la->addWidget(removerAt);
    lay->addWidget(ga);
    auto definirAtalho = [this](const QKeySequence &k) {
        const QString erro = Atalho::definir(k);
        if (!erro.isEmpty()) QMessageBox::warning(this, windowTitle(), erro);
        m_atalho->setKeySequence(Atalho::atual());
    };
    connect(definirAt, &QPushButton::clicked, this, [=] { definirAtalho(m_atalho->keySequence()); });
    connect(removerAt, &QPushButton::clicked, this, [=] { definirAtalho({}); });

    auto *gm = new QGroupBox(tr("Ajustes guardados pelo menu"));
    auto *lm = new QVBoxLayout(gm);
    auto *txt = new QLabel(tr("Controles e filtros escolhidos aqui ficam em <code>%1</code>, que vale sempre que o jogo "
                              "é aberto pelo menu (e passam para o retroarch.cfg quando o RetroArch está fechado). "
                              "Se você preferir o que configurar dentro do próprio RetroArch, esqueça-os.")
                               .arg(Ra::arquivoExtra().toHtmlEscaped()));
    txt->setWordWrap(true);
    auto *esquecer = new QPushButton(tr("Esquecer os ajustes do menu"));
    lm->addWidget(txt);
    lm->addWidget(esquecer, 0, Qt::AlignLeft);
    lay->addWidget(gm);
    connect(esquecer, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, windowTitle(), tr("Esquecer controles e filtros guardados pelo menu?")) != QMessageBox::Yes)
            return;
        Ra::esquecerAjustes();
        m_controles->recarregar();
        preencherFiltros();
    });

    auto *sobre = new QLabel(tr("Menu do RetroArch %1 — usa os comandos de rede do RetroArch "
                                "(UDP 127.0.0.1:55355).<br>Configuração: <code>%2</code>")
                                 .arg(QStringLiteral(APP_VERSION), Ra::arquivoCfg().toHtmlEscaped()));
    sobre->setWordWrap(true);
    lay->addWidget(sobre);
    lay->addStretch(1);
    return w;
}
