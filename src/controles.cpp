#include "controles.h"
#include "esquemas.h"
#include "pistola.h"
#include "retroarch.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QHeaderView>
#include <QKeyEvent>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSocketNotifier>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>
#include <functional>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

// ---------------------------------------------------------------- nomes das teclas

QString nomeTeclaRetroArch(int c) {
    static const QHash<int, QString> nomes = [] {
        QHash<int, QString> n;
        const int codLetras[] = {KEY_A, KEY_B, KEY_C, KEY_D, KEY_E, KEY_F, KEY_G, KEY_H, KEY_I, KEY_J, KEY_K, KEY_L, KEY_M,
                                 KEY_N, KEY_O, KEY_P, KEY_Q, KEY_R, KEY_S, KEY_T, KEY_U, KEY_V, KEY_W, KEY_X, KEY_Y, KEY_Z};
        for (int i = 0; i < 26; ++i) n[codLetras[i]] = QString(QChar('a' + i));
        const int codNum[] = {KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9};
        const int codKp[] = {KEY_KP0, KEY_KP1, KEY_KP2, KEY_KP3, KEY_KP4, KEY_KP5, KEY_KP6, KEY_KP7, KEY_KP8, KEY_KP9};
        for (int i = 0; i < 10; ++i) {
            n[codNum[i]] = QStringLiteral("num%1").arg(i);
            n[codKp[i]] = QStringLiteral("keypad%1").arg(i);
        }
        const int codF[] = {KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11, KEY_F12};
        for (int i = 0; i < 12; ++i) n[codF[i]] = QStringLiteral("f%1").arg(i + 1);
        const QList<QPair<int, const char *>> outras = {
            {KEY_ESC, "escape"}, {KEY_MINUS, "minus"}, {KEY_EQUAL, "equals"}, {KEY_BACKSPACE, "backspace"},
            {KEY_TAB, "tab"}, {KEY_LEFTBRACE, "leftbracket"}, {KEY_RIGHTBRACE, "rightbracket"},
            {KEY_ENTER, "enter"}, {KEY_LEFTCTRL, "ctrl"}, {KEY_SEMICOLON, "semicolon"}, {KEY_APOSTROPHE, "quote"},
            {KEY_GRAVE, "backquote"}, {KEY_LEFTSHIFT, "shift"}, {KEY_BACKSLASH, "backslash"}, {KEY_COMMA, "comma"},
            {KEY_DOT, "period"}, {KEY_SLASH, "slash"}, {KEY_RIGHTSHIFT, "rshift"}, {KEY_KPASTERISK, "multiply"},
            {KEY_LEFTALT, "alt"}, {KEY_SPACE, "space"}, {KEY_CAPSLOCK, "capslock"}, {KEY_NUMLOCK, "numlock"},
            {KEY_SCROLLLOCK, "scroll_lock"}, {KEY_KPMINUS, "kp_minus"}, {KEY_KPPLUS, "kp_plus"},
            {KEY_KPDOT, "kp_period"}, {KEY_102ND, "oem102"}, {KEY_KPENTER, "kp_enter"}, {KEY_RIGHTCTRL, "rctrl"},
            {KEY_KPSLASH, "divide"}, {KEY_SYSRQ, "print_screen"}, {KEY_RIGHTALT, "ralt"}, {KEY_HOME, "home"},
            {KEY_UP, "up"}, {KEY_PAGEUP, "pageup"}, {KEY_LEFT, "left"}, {KEY_RIGHT, "right"}, {KEY_END, "end"},
            {KEY_DOWN, "down"}, {KEY_PAGEDOWN, "pagedown"}, {KEY_INSERT, "insert"}, {KEY_DELETE, "del"},
            {KEY_KPEQUAL, "kp_equals"}, {KEY_PAUSE, "pause"}, {KEY_COMPOSE, "menu"},
        };
        for (const auto &p : outras) n[p.first] = QString::fromLatin1(p.second);
        return n;
    }();
    return nomes.value(c);
}

// ---------------------------------------------------------------- leitor evdev

namespace {
constexpr int bytesPara(int bits) { return bits / 8 + 1; }
bool bit(const unsigned char *b, int i) { return b[i / 8] & (1 << (i % 8)); }
double normalizar(const input_absinfo &a, int v) { return (v - a.minimum) * 2.0 / (a.maximum - a.minimum) - 1.0; }
} // namespace

struct LeitorControles::Disp {
    int fd = -1;
    QString nome;
    int vendor = 0, produto = 0;
    QSocketNotifier *aviso = nullptr;
    QHash<int, int> botoes;            // código evdev -> número do botão no RetroArch
    QHash<int, int> eixos;             // código evdev -> número do eixo no RetroArch
    QHash<int, input_absinfo> info;
    QHash<int, double> repouso;        // posição solta de cada eixo (-1 gatilho, 0 analógico)
};

LeitorControles::LeitorControles(QObject *pai) : QObject(pai) {
    const QStringList eventos = QDir(QStringLiteral("/dev/input")).entryList({QStringLiteral("event*")}, QDir::System);
    for (const QString &e : eventos) {
        const int fd = ::open(QFile::encodeName(QStringLiteral("/dev/input/") + e).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned char teclas[bytesPara(KEY_MAX)] = {};
        unsigned char abs[bytesPara(ABS_MAX)] = {};
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof teclas), teclas);
        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs), abs);
        if (!bit(teclas, BTN_GAMEPAD) && !bit(teclas, BTN_JOYSTICK)) {
            ::close(fd);
            continue;
        }
        auto *d = new Disp;
        d->fd = fd;
        char nome[256] = {};
        ioctl(fd, EVIOCGNAME(sizeof nome - 1), nome);
        d->nome = QString::fromUtf8(nome);
        input_id id{};
        if (ioctl(fd, EVIOCGID, &id) == 0) {
            d->vendor = id.vendor;
            d->produto = id.product;
        }

        // Mesma ordem do udev_joypad.c do RetroArch.
        int n = 0;
        auto botao = [&](int i) { if (bit(teclas, i) && n < 64) d->botoes[i] = n++; };
        for (int i = KEY_UP; i <= KEY_DOWN; ++i) botao(i);
        for (int i = BTN_MISC; i < KEY_MAX; ++i) botao(i);
        for (int i = 0; i < KEY_UP; ++i) botao(i);
        for (int i = KEY_DOWN + 1; i < BTN_MISC; ++i) botao(i);
        int a = 0;
        for (int i = 0; i < ABS_MISC; ++i) {
            if (i == ABS_HAT0X) {   // direcionais (hats) são tratados à parte
                i = ABS_HAT3Y;
                continue;
            }
            input_absinfo ai{};
            if (!bit(abs, i) || ioctl(fd, EVIOCGABS(i), &ai) < 0 || ai.maximum <= ai.minimum) continue;
            d->info[i] = ai;
            d->eixos[i] = a++;
            // Gatilho solto fica no mínimo; analógico solto, no meio. O valor lido ao abrir não serve:
            // no Bluetooth ele pode estar velho (aí o gatilho “solto” parecia apertado ao contrário).
            const bool gatilho = i == ABS_GAS || i == ABS_BRAKE
                                 || ((i == ABS_Z || i == ABS_RZ) && normalizar(ai, ai.value) < -0.8);
            d->repouso[i] = gatilho ? -1.0 : 0.0;
        }
        d->aviso = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(d->aviso, &QSocketNotifier::activated, this, [this, d] { ler(d); });
        m_disps << d;
    }
}

LeitorControles::~LeitorControles() {
    for (Disp *d : std::as_const(m_disps)) {
        delete d->aviso;
        ::close(d->fd);
        delete d;
    }
}

QStringList LeitorControles::nomes() const {
    QStringList l;
    for (const Disp *d : m_disps) l << d->nome;
    return l;
}

QList<LeitorControles::Info> LeitorControles::dispositivos() const {
    QList<Info> l;
    for (const Disp *d : m_disps) l << Info{d->nome, d->vendor, d->produto};
    return l;
}

void LeitorControles::ler(Disp *d) {
    input_event evs[64];
    ssize_t lidos;
    while ((lidos = ::read(d->fd, evs, sizeof evs)) > 0) {
        for (size_t i = 0; i < size_t(lidos) / sizeof(input_event); ++i) {
            const input_event &ev = evs[i];
            const int indice = int(m_disps.indexOf(d));
            if (ev.type == EV_KEY && ev.value != 2 && d->botoes.contains(ev.code))
                emit estado(indice, QStringLiteral("btn"), QString::number(d->botoes[ev.code]), ev.value);
            else if (ev.type == EV_ABS && ev.code >= ABS_HAT0X && ev.code <= ABS_HAT3Y) {
                const int hat = (ev.code - ABS_HAT0X) / 2;
                const bool x = (ev.code - ABS_HAT0X) % 2 == 0;
                const QString h = QStringLiteral("h%1").arg(hat);
                emit estado(indice, QStringLiteral("btn"), h + (x ? QStringLiteral("left") : QStringLiteral("up")), ev.value < 0);
                emit estado(indice, QStringLiteral("btn"), h + (x ? QStringLiteral("right") : QStringLiteral("down")), ev.value > 0);
            } else if (ev.type == EV_ABS && d->eixos.contains(ev.code))
                emit estado(indice, QStringLiteral("axis"), QString::number(d->eixos[ev.code]), normalizar(d->info[ev.code], ev.value));
            if (ev.type == EV_KEY && ev.value == 1 && d->botoes.contains(ev.code)) {
                emit capturado(QStringLiteral("btn"), QString::number(d->botoes[ev.code]), d->nome);
            } else if (ev.type == EV_ABS && ev.code >= ABS_HAT0X && ev.code <= ABS_HAT3Y) {
                if (ev.value == 0) continue;
                const int hat = (ev.code - ABS_HAT0X) / 2;
                const bool x = (ev.code - ABS_HAT0X) % 2 == 0;
                const char *dir = x ? (ev.value < 0 ? "left" : "right") : (ev.value < 0 ? "up" : "down");
                emit capturado(QStringLiteral("btn"), QStringLiteral("h%1%2").arg(hat).arg(QLatin1String(dir)), d->nome);
            } else if (ev.type == EV_ABS && d->eixos.contains(ev.code)) {
                const double v = normalizar(d->info[ev.code], ev.value);
                const double solto = d->repouso[ev.code];
                if (std::fabs(v - solto) > 0.6)   // gatilho: só para “+”; analógico: o lado empurrado
                    emit capturado(QStringLiteral("axis"),
                                   QStringLiteral("%1%2").arg(v > solto ? '+' : '-').arg(d->eixos[ev.code]), d->nome);
            }
        }
    }
}

// ---------------------------------------------------------------- diálogo de captura

DialogoCaptura::DialogoCaptura(bool controle, const QString &acao, QWidget *pai) : QDialog(pai), m_controle(controle) {
    setWindowTitle(acao);
    auto *lay = new QVBoxLayout(this);
    auto *titulo = new QLabel(controle ? tr("Aperte o botão do controle para <b>%1</b>…").arg(acao.toHtmlEscaped())
                                       : tr("Aperte a tecla para <b>%1</b>…").arg(acao.toHtmlEscaped()));
    m_aviso = new QLabel;
    m_aviso->setWordWrap(true);
    lay->addWidget(titulo);
    lay->addWidget(m_aviso);

    auto *botoes = new QDialogButtonBox;
    auto *limpar = botoes->addButton(tr("Limpar"), QDialogButtonBox::ResetRole);
    auto *cancelar = botoes->addButton(QDialogButtonBox::Cancel);
    // Os botões não pegam o foco: Espaço/Enter têm de chegar aqui como teclas.
    limpar->setFocusPolicy(Qt::NoFocus);
    cancelar->setFocusPolicy(Qt::NoFocus);
    lay->addWidget(botoes);
    connect(limpar, &QPushButton::clicked, this, [this] { m_tipo = QStringLiteral("limpar"); accept(); });
    connect(cancelar, &QPushButton::clicked, this, &QDialog::reject);

    if (controle) {
        auto *leitor = new LeitorControles(this);
        if (leitor->quantos() == 0)
            m_aviso->setText(tr("Nenhum controle encontrado. Ligue o controle e abra esta janela de novo."));
        else
            m_aviso->setText(tr("Controles: %1").arg(leitor->nomes().join(QStringLiteral(", "))));
        // Gatilhos mandam um botão e um eixo ao mesmo tempo: junta o que chegar no primeiro 0,3 s.
        auto *espera = new QTimer(this);
        espera->setSingleShot(true);
        connect(espera, &QTimer::timeout, this, [this] {
            m_tipo = QStringLiteral("controle");
            accept();
        });
        connect(leitor, &LeitorControles::capturado, this, [this, espera](const QString &tipo, const QString &valor) {
            if (!m_tipo.isEmpty()) return;
            if (tipo == QLatin1String("btn") && m_botao.isEmpty()) m_botao = valor;
            if (tipo == QLatin1String("axis") && m_eixo.isEmpty()) m_eixo = valor;
            if (!espera->isActive()) espera->start(300);
        });
    } else {
        m_aviso->setText(tr("Esc cancela."));
    }
    setFocusPolicy(Qt::StrongFocus);
    setFocus();
}

void DialogoCaptura::keyPressEvent(QKeyEvent *e) {
    if (m_controle) {
        QDialog::keyPressEvent(e);
        return;
    }
    if (e->isAutoRepeat()) return;
    if (e->key() == Qt::Key_Escape) {   // Esc cancela, como em qualquer janela
        reject();
        return;
    }
    const QString nome = nomeTeclaRetroArch(int(e->nativeScanCode()) - 8);
    if (nome.isEmpty()) {
        m_aviso->setText(tr("Essa tecla o RetroArch não reconhece. Escolha outra."));
        return;
    }
    m_tipo = QStringLiteral("key");
    m_valor = nome;
    accept();
}

// ---------------------------------------------------------------- página

namespace {

struct Acao {
    const char *id;
    const char *rotulo;
};

const QList<Acao> JOGADOR = {
    {"b", "B"}, {"a", "A"}, {"y", "Y"}, {"x", "X"}, {"select", "Select"}, {"start", "Start"},
    {"up", "Cima"}, {"down", "Baixo"}, {"left", "Esquerda"}, {"right", "Direita"},
    {"l", "L"}, {"r", "R"}, {"l2", "L2"}, {"r2", "R2"}, {"l3", "L3"}, {"r3", "R3"},
    {"l_x_minus", "Analógico esquerdo ←"}, {"l_x_plus", "Analógico esquerdo →"},
    {"l_y_minus", "Analógico esquerdo ↑"}, {"l_y_plus", "Analógico esquerdo ↓"},
    {"r_x_minus", "Analógico direito ←"}, {"r_x_plus", "Analógico direito →"},
    {"r_y_minus", "Analógico direito ↑"}, {"r_y_plus", "Analógico direito ↓"},
};

const QList<Acao> ATALHOS = {
    {"enable_hotkey", "Tecla de ativação dos atalhos"},
    {"menu_toggle", "Menu do RetroArch"},
    {"exit_emulator", "Sair do RetroArch"},
    {"close_content", "Fechar o jogo"},
    {"reset", "Reiniciar o jogo"},
    {"save_state", "Salvar no slot atual"},
    {"load_state", "Carregar do slot atual"},
    {"state_slot_increase", "Próximo slot"},
    {"state_slot_decrease", "Slot anterior"},
    {"pause_toggle", "Pausa"},
    {"hold_fast_forward", "Acelerar (segurar)"},
    {"toggle_fullscreen", "Tela cheia"},
    {"screenshot", "Captura de tela"},
};

const QList<Acao> PISTOLA = {
    {"gun_trigger", "Gatilho"}, {"gun_offscreen_shot", "Recarregar"}, {"gun_start", "Start"},
};

bool vazio(const QString &v) { return v.isEmpty() || v == QLatin1String("nul"); }

/** Nome da ação para mostrar ao usuário ("input_exit_emulator" -> "Sair do RetroArch"). */
QString rotuloDaChave(const QString &chave) {
    for (const Acao &a : JOGADOR)
        for (int j = 1; j <= 2; ++j)
            if (chave == QStringLiteral("input_player%1_").arg(j) + QLatin1String(a.id))
                return QObject::tr("Jogador %1: %2").arg(j).arg(QObject::tr(a.rotulo));
    for (const Acao &a : ATALHOS)
        if (chave == QStringLiteral("input_") + QLatin1String(a.id)) return QObject::tr(a.rotulo);
    for (const Acao &a : PISTOLA)
        for (int j = 1; j <= 2; ++j)
            if (chave == QStringLiteral("input_player%1_").arg(j) + QLatin1String(a.id))
                return QObject::tr("Jogador %1: pistola, %2").arg(j).arg(QObject::tr(a.rotulo).toLower());
    return chave.mid(6);   // sem "input_"
}

/**
 * Janela de perfis salvos: lista e botões para salvar o que está valendo agora (como novo ou por cima
 * de um), restaurar, renomear e excluir. Cada ação chama a função dada (que devolve false com o motivo).
 */
struct AcoesPerfis {
    std::function<QList<QPair<QString, QString>>()> listar;     // nome, detalhe
    std::function<bool(const QString &, QString *)> salvar;
    std::function<bool(const QString &, QString *)> restaurar;
    std::function<bool(const QString &, const QString &, QString *)> renomear;
    std::function<bool(const QString &, QString *)> excluir;
};

void gerenciarPerfis(QWidget *pai, const QString &titulo, const QString &explicacao, const QString &sugestao,
                     const AcoesPerfis &acoes) {
    QDialog d(pai);
    d.setWindowTitle(titulo);
    auto *lay = new QVBoxLayout(&d);
    auto *texto = new QLabel(explicacao);
    texto->setWordWrap(true);
    lay->addWidget(texto);
    auto *corpo = new QHBoxLayout;
    auto *lista = new QListWidget;
    corpo->addWidget(lista, 1);
    auto *coluna = new QVBoxLayout;
    const auto bt = [&](const QString &t, const QString &icone) {
        auto *b = new QPushButton(QIcon::fromTheme(icone), t);
        coluna->addWidget(b);
        return b;
    };
    auto *novo = bt(QObject::tr("Salvar como novo…"), QStringLiteral("document-save-as"));
    auto *substituir = bt(QObject::tr("Substituir pelo atual"), QStringLiteral("document-save"));
    auto *restaurar = bt(QObject::tr("Restaurar"), QStringLiteral("document-open"));
    auto *renomear = bt(QObject::tr("Renomear…"), QStringLiteral("edit-rename"));
    auto *excluir = bt(QObject::tr("Excluir…"), QStringLiteral("edit-delete"));
    coluna->addStretch(1);
    auto *fechar = bt(QObject::tr("Fechar"), QStringLiteral("window-close"));
    corpo->addLayout(coluna);
    lay->addLayout(corpo, 1);
    novo->setToolTip(QObject::tr("Guarda o que está valendo agora com um nome novo."));
    substituir->setToolTip(QObject::tr("Grava o que está valendo agora por cima do perfil escolhido."));
    restaurar->setToolTip(QObject::tr("Volta a usar o perfil escolhido."));

    const auto encher = [&](const QString &escolher) {
        lista->clear();
        for (const auto &p : acoes.listar()) {
            auto *it = new QListWidgetItem(p.second.isEmpty() ? p.first : QStringLiteral("%1 — %2").arg(p.first, p.second), lista);
            it->setData(Qt::UserRole, p.first);
            if (p.first == escolher) lista->setCurrentItem(it);
        }
        if (!lista->currentItem() && lista->count()) lista->setCurrentRow(0);
    };
    const auto atual = [&] { return lista->currentItem() ? lista->currentItem()->data(Qt::UserRole).toString() : QString(); };
    const auto atualizar = [&] {
        const bool tem = lista->currentItem();
        substituir->setEnabled(tem);
        restaurar->setEnabled(tem);
        renomear->setEnabled(tem);
        excluir->setEnabled(tem);
    };
    const auto falhou = [&](const QString &erro) { QMessageBox::warning(&d, titulo, erro); };
    QObject::connect(lista, &QListWidget::currentItemChanged, &d, atualizar);
    QObject::connect(lista, &QListWidget::itemActivated, restaurar, &QPushButton::click);
    QObject::connect(fechar, &QPushButton::clicked, &d, &QDialog::accept);
    QObject::connect(novo, &QPushButton::clicked, &d, [&] {
        bool ok = false;
        const QString nome = QInputDialog::getText(&d, titulo, QObject::tr("Nome do novo perfil:"), QLineEdit::Normal,
                                                   sugestao, &ok).trimmed();
        if (!ok || nome.isEmpty()) return;
        for (const auto &p : acoes.listar())
            if (p.first.compare(nome, Qt::CaseInsensitive) == 0) {
                falhou(QObject::tr("Já existe um perfil “%1”. Escolha-o na lista e use “Substituir pelo atual”.").arg(p.first));
                return;
            }
        QString erro;
        if (!acoes.salvar(nome, &erro)) return falhou(erro);
        encher(nome);
    });
    QObject::connect(substituir, &QPushButton::clicked, &d, [&] {
        const QString nome = atual();
        if (QMessageBox::question(&d, titulo, QObject::tr("Gravar o que está valendo agora por cima do perfil “%1”?").arg(nome))
            != QMessageBox::Yes)
            return;
        QString erro;
        if (!acoes.salvar(nome, &erro)) return falhou(erro);
        encher(nome);
    });
    QObject::connect(restaurar, &QPushButton::clicked, &d, [&] {
        const QString nome = atual();
        if (nome.isEmpty()) return;
        QString erro;
        if (!acoes.restaurar(nome, &erro)) return falhou(erro);
        QMessageBox::information(&d, titulo, QObject::tr("Perfil “%1” restaurado. Vale na próxima vez que o jogo for aberto.").arg(nome));
    });
    QObject::connect(renomear, &QPushButton::clicked, &d, [&] {
        const QString nome = atual();
        bool ok = false;
        const QString novoNome = QInputDialog::getText(&d, titulo, QObject::tr("Novo nome para “%1”:").arg(nome),
                                                       QLineEdit::Normal, nome, &ok).trimmed();
        if (!ok || novoNome.isEmpty() || novoNome == nome) return;
        QString erro;
        if (!acoes.renomear(nome, novoNome, &erro)) return falhou(erro);
        encher(novoNome);
    });
    QObject::connect(excluir, &QPushButton::clicked, &d, [&] {
        const QString nome = atual();
        if (QMessageBox::question(&d, titulo, QObject::tr("Excluir o perfil “%1”?").arg(nome)) != QMessageBox::Yes) return;
        QString erro;
        if (!acoes.excluir(nome, &erro)) return falhou(erro);
        encher({});
    });
    encher({});
    atualizar();
    d.resize(qMax(560, lista->sizeHintForColumn(0) + 230), 360);
    d.exec();
}

QString textoControle(const QString &btn, const QString &eixo) {
    if (!vazio(btn) && !vazio(eixo)) return textoControle(btn, {}) + QStringLiteral(" + ") + textoControle({}, eixo);
    if (!vazio(btn)) {
        if (btn.startsWith(QLatin1Char('h'))) {
            static const QHash<QString, QString> dir = {{QStringLiteral("up"), QStringLiteral("↑")},
                                                         {QStringLiteral("down"), QStringLiteral("↓")},
                                                         {QStringLiteral("left"), QStringLiteral("←")},
                                                         {QStringLiteral("right"), QStringLiteral("→")}};
            static const QRegularExpression hat(QStringLiteral("^h\\d+([a-z]+)$"));
            return QObject::tr("Direcional %1").arg(dir.value(hat.match(btn).captured(1), btn));
        }
        return QObject::tr("Botão %1").arg(btn);
    }
    if (!vazio(eixo)) return QObject::tr("Eixo %1").arg(eixo);
    return {};
}

} // namespace

QString rotuloDaAcao(const QString &chave) { return rotuloDaChave(chave); }

QString textoDoControle(const QString &btn, const QString &eixo) { return textoControle(btn, eixo); }

PaginaControles::PaginaControles(QWidget *pai) : QWidget(pai) {
    auto *externo = new QVBoxLayout(this);
    externo->setContentsMargins(0, 0, 0, 0);
    auto *abas = new QTabWidget;
    externo->addWidget(abas);
    auto *atual = new QWidget;
    abas->addTab(atual, tr("Configuração atual"));
    auto *esquemas = new PaginaEsquemas;
    abas->addTab(esquemas, tr("Esquemas dos consoles"));
    connect(esquemas, &PaginaEsquemas::mudou, this, [this] {
        recarregar();
        emit teclasMudaram();
    });
    abas->addTab(new PaginaPistola, tr("Pistola (Saturn)"));
    auto *lay = new QVBoxLayout(atual);
    m_grupo = new QComboBox;
    m_grupo->addItems({tr("Jogador 1"), tr("Jogador 2"), tr("Atalhos (teclas de função)")});
    auto *topo = new QHBoxLayout;
    topo->addWidget(m_grupo);
    // Qual controle conectado é deste jogador (input_playerN_joypad_index; 0 = o primeiro).
    m_rotuloControle = new QLabel(tr("Usa o:"));
    m_qualControle = new QComboBox;
    for (int i = 0; i < 8; ++i) m_qualControle->addItem(tr("Controle %1").arg(i + 1), i);
    m_qualControle->setToolTip(tr("Ordem em que o RetroArch encontrou os controles: o primeiro ligado é o 1."));
    topo->addWidget(m_rotuloControle);
    topo->addWidget(m_qualControle);
    m_seisBotoes = new QCheckBox(tr("Mega Drive: controle de 6 botões"));
    m_seisBotoes->setToolTip(tr("Genesis Plus GX e PicoDrive usam o controle de 6 botões (X, Y, Z e Mode) em todos os jogos.\n"
                                "Desligado: o Genesis Plus GX só usa 6 botões nos jogos que declaram suporte; "
                                "o PicoDrive usa 3 botões.\n"
                                "Alguns jogos antigos de 3 botões funcionam mal com o de 6 (ex.: Ms. Pac-Man)."));
    topo->addWidget(m_seisBotoes);
    topo->addStretch(1);
    lay->addLayout(topo);
    connect(m_qualControle, &QComboBox::activated, this, [this] {
        Ra::definir({{prefixo() + QStringLiteral("joypad_index"), m_qualControle->currentData().toString()}});
    });
    connect(m_seisBotoes, &QCheckBox::toggled, this, [this](bool ligado) {
        QString erro;
        if (!Ra::definirSeisBotoesMegaDrive(jogador(), ligado, &erro)) {
            QMessageBox::warning(this, tr("Controle de 6 botões"), erro);
            recarregar();
        } else if (Ra::processoAberto()) {
            QMessageBox::information(this, tr("Controle de 6 botões"),
                                     tr("Vale na próxima vez que o jogo for aberto. Se o jogo aberto agora é de Mega Drive, "
                                        "feche-o e marque de novo: ao fechar, o RetroArch regrava as opções e o "
                                        "remapeamento do núcleo com o que tinha antes."));
        }
    });

    m_tabela = new QTableWidget(0, 3);
    m_tabela->setHorizontalHeaderLabels({tr("Ação"), tr("Teclado"), tr("Controle")});
    m_tabela->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_tabela->verticalHeader()->hide();
    m_tabela->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tabela->setSelectionMode(QAbstractItemView::SingleSelection);
    lay->addWidget(m_tabela, 1);

    auto *nota = new QLabel(tr("Clique duas vezes (ou Enter) numa célula para trocar. "
                               "“Automático” = o RetroArch usa a configuração que já conhece do seu controle. "
                               "As mudanças valem na próxima vez que o jogo for aberto."));
    nota->setWordWrap(true);
    lay->addWidget(nota);
    auto *controle = new QPushButton(QIcon::fromTheme(QStringLiteral("input-gaming")), tr("Controle…"));
    controle->setToolTip(tr("Perfis salvos do controle: salvar a coluna Controle, restaurar, renomear e excluir."));
    auto *teclado = new QPushButton(QIcon::fromTheme(QStringLiteral("input-keyboard")), tr("Teclado…"));
    teclado->setToolTip(tr("Perfis salvos do teclado (jogadores 1 e 2 e atalhos): salvar, restaurar, renomear e excluir."));
    auto *botoes = new QHBoxLayout;
    botoes->addWidget(new QLabel(tr("Perfis salvos:")));
    botoes->addWidget(controle);
    botoes->addWidget(teclado);
    botoes->addStretch(1);
    lay->addLayout(botoes);
    connect(controle, &QPushButton::clicked, this, &PaginaControles::perfisDoControle);
    connect(teclado, &QPushButton::clicked, this, &PaginaControles::perfisDoTeclado);

    connect(m_grupo, &QComboBox::currentIndexChanged, this, &PaginaControles::recarregar);
    connect(m_tabela, &QTableWidget::cellActivated, this, &PaginaControles::editar);
    connect(m_tabela, &QTableWidget::cellDoubleClicked, this, &PaginaControles::editar);
    recarregar();
}

int PaginaControles::jogador() const {
    return m_grupo->currentIndex() < 2 ? m_grupo->currentIndex() + 1 : 0;
}

QString PaginaControles::prefixo() const {
    return jogador() ? QStringLiteral("input_player%1_").arg(jogador()) : QStringLiteral("input_");
}

void PaginaControles::recarregar() {
    const bool jogador = this->jogador() != 0;
    const QList<Acao> &acoes = jogador ? JOGADOR : ATALHOS;
    const QString prefixo = this->prefixo();
    m_rotuloControle->setVisible(jogador);
    m_qualControle->setVisible(jogador);
    m_seisBotoes->setVisible(jogador);
    if (jogador) {
        const QSignalBlocker bloqueio(m_seisBotoes);
        m_seisBotoes->setChecked(Ra::seisBotoesMegaDrive(this->jogador()));
        bool ok = false;
        const int indice = Ra::valor(prefixo + QStringLiteral("joypad_index")).toInt(&ok);
        m_qualControle->setCurrentIndex(ok ? qBound(0, indice, 7) : this->jogador() - 1);
    }
    const int linhaAtual = m_tabela->currentRow(), colunaAtual = m_tabela->currentColumn();
    m_tabela->setRowCount(acoes.size());
    for (int i = 0; i < acoes.size(); ++i) {
        const QString chave = prefixo + QLatin1String(acoes[i].id);
        const QString tecla = Ra::valor(chave);
        QString controle = textoControle(Ra::valor(chave + QStringLiteral("_btn")), Ra::valor(chave + QStringLiteral("_axis")));
        if (controle.isEmpty()) controle = jogador ? tr("Automático") : QStringLiteral("—");
        auto *a = new QTableWidgetItem(tr(acoes[i].rotulo));
        a->setData(Qt::UserRole, chave);
        m_tabela->setItem(i, 0, a);
        m_tabela->setItem(i, 1, new QTableWidgetItem(vazio(tecla) ? QStringLiteral("—") : tecla));
        m_tabela->setItem(i, 2, new QTableWidgetItem(controle));
    }
    if (linhaAtual >= 0) m_tabela->setCurrentCell(qMin(linhaAtual, acoes.size() - 1), colunaAtual);
}

void PaginaControles::editar(int linha, int coluna) {
    if (coluna == 0) coluna = 1;
    const QString chave = m_tabela->item(linha, 0)->data(Qt::UserRole).toString();
    DialogoCaptura d(coluna == 2, m_tabela->item(linha, 0)->text(), this);
    if (d.exec() != QDialog::Accepted) return;
    const QString nul = QStringLiteral("nul");
    QHash<QString, QString> v;
    if (coluna == 1) {
        if (d.tipo() == QLatin1String("key")) {
            QStringList outros = Ra::usosDaTecla(d.valor());
            outros.removeAll(chave);
            QStringList nomes;
            for (const QString &o : std::as_const(outros)) nomes << QStringLiteral("• ") + rotuloDaChave(o);
            if (!nomes.isEmpty()
                && QMessageBox::question(this, tr("Tecla em uso"),
                                         tr("A tecla “%1” já é usada em:\n%2\n\nUsar também aqui? As duas ações vão "
                                            "acontecer juntas quando você apertar.")
                                             .arg(d.valor(), nomes.join(QLatin1Char('\n'))))
                       != QMessageBox::Yes)
                return;
        }
        v[chave] = d.tipo() == QLatin1String("limpar") ? nul : d.valor();
    } else {
        const bool limpar = d.tipo() == QLatin1String("limpar");
        if (!limpar && !d.botao().isEmpty()) {
            QStringList nomes;
            for (const QString &o : Ra::usosDoBotao(d.botao(), chave)) nomes << QStringLiteral("• ") + rotuloDaChave(o);
            if (!nomes.isEmpty()
                && QMessageBox::question(this, tr("Botão em uso"),
                                         tr("Esse botão do controle já é usado em:\n%1\n\nUsar também aqui? As duas ações vão "
                                            "acontecer juntas quando você apertar.").arg(nomes.join(QLatin1Char('\n'))))
                       != QMessageBox::Yes)
                return;
        }
        v[chave + QStringLiteral("_btn")] = limpar || d.botao().isEmpty() ? nul : d.botao();
        v[chave + QStringLiteral("_axis")] = limpar || d.eixo().isEmpty() ? nul : d.eixo();
    }
    Ra::definir(v);
    recarregar();
    emit teclasMudaram();
}

bool PaginaControles::salvarControle(const QString &nome, QString *erro) {
    LeitorControles leitor;
    const QList<LeitorControles::Info> ligados = leitor.dispositivos();
    if (ligados.isEmpty()) {
        *erro = tr("Nenhum controle ligado. Ligue o controle e tente de novo.");
        return false;
    }
    int escolhido = 0;
    if (ligados.size() > 1) {
        QStringList nomes;
        for (const auto &c : ligados) nomes << c.nome;
        bool ok = false;
        const QString n = QInputDialog::getItem(this, tr("Perfil do controle"), tr("Controle:"), nomes, 0, false, &ok);
        if (!ok) {
            *erro = tr("Nenhum controle escolhido.");
            return false;
        }
        escolhido = int(nomes.indexOf(n));
    }
    const auto &c = ligados[escolhido];
    QHash<QString, QString> binds;
    for (const Acao &a : JOGADOR) {
        const QString chave = (jogador() ? prefixo() : QStringLiteral("input_player1_")) + QLatin1String(a.id);
        binds[QLatin1String(a.id) + QStringLiteral("_btn")] = Ra::valor(chave + QStringLiteral("_btn"));
        binds[QLatin1String(a.id) + QStringLiteral("_axis")] = Ra::valor(chave + QStringLiteral("_axis"));
    }
    // O botão de abrir o menu só vai junto se não for também um botão de jogo (senão o jogo abre o menu).
    const QString menu = Ra::valor(QStringLiteral("input_menu_toggle_btn"));
    bool menuEmUso = false;
    for (auto it = binds.cbegin(); it != binds.cend(); ++it)
        if (it.key().endsWith(QLatin1String("_btn")) && it.value() == menu) menuEmUso = true;
    if (!menuEmUso) binds[QStringLiteral("menu_toggle_btn")] = menu;
    for (auto it = binds.begin(); it != binds.end();)   // “Automático”: fica o que o perfil ativo já tem
        it = vazio(it.value()) ? binds.erase(it) : std::next(it);
    const QString arq = Ra::salvarPerfilControle(c.nome, c.vendor, c.produto, binds, erro);
    return !arq.isEmpty() && Ra::guardarPerfilControle(nome, arq, erro);
}

bool PaginaControles::aplicarControle(const QString &nome, QString *erro) {
    if (Ra::restaurarPerfilControle(nome, erro).isEmpty()) return false;
    // Os botões da tabela (input_playerN_*_btn/_axis) valem mais que o perfil: sem trocá-los, o que
    // foi configurado depois (ex.: para outro console) continuaria valendo por cima do perfil restaurado.
    const QHash<QString, QString> perfil = Ra::bindsPerfilControle(nome);
    const QString pre = jogador() ? prefixo() : QStringLiteral("input_player1_");
    const QString nul = QStringLiteral("nul");
    QHash<QString, QString> v;
    for (const Acao &a : JOGADOR) {
        const QString id = QLatin1String(a.id);
        v[pre + id + QStringLiteral("_btn")] = perfil.value(QStringLiteral("input_") + id + QStringLiteral("_btn"), nul);
        v[pre + id + QStringLiteral("_axis")] = perfil.value(QStringLiteral("input_") + id + QStringLiteral("_axis"), nul);
    }
    // O botão do menu não pode ser um botão de jogo: se for, fica sem botão (o F1 continua abrindo o menu).
    QString menu = perfil.value(QStringLiteral("input_menu_toggle_btn"), nul);
    for (auto it = v.cbegin(); it != v.cend(); ++it)
        if (it.key().endsWith(QLatin1String("_btn")) && it.value() == menu) menu = nul;
    v[QStringLiteral("input_menu_toggle_btn")] = menu;
    Ra::definir(v);
    recarregar();
    emit teclasMudaram();
    return true;
}

void PaginaControles::perfisDoControle() {
    const int j = jogador() ? jogador() : 1;
    AcoesPerfis acoes;
    acoes.listar = [] {
        QList<QPair<QString, QString>> l;
        for (const auto &p : Ra::perfisControle()) l << qMakePair(p.nome, p.controle);
        return l;
    };
    acoes.salvar = [this](const QString &n, QString *e) { return salvarControle(n, e); };
    acoes.restaurar = [this](const QString &n, QString *e) { return aplicarControle(n, e); };
    acoes.renomear = [](const QString &a, const QString &b, QString *e) { return Ra::renomearPerfilControle(a, b, e); };
    acoes.excluir = [](const QString &n, QString *e) { return Ra::excluirPerfilControle(n, e); };
    gerenciarPerfis(this, tr("Perfis do controle"),
                    tr("Um perfil do controle guarda a coluna Controle do <b>Jogador %1</b> (o escolhido no alto da "
                       "página). Restaurar põe esses botões de volta para esse jogador. As teclas não mudam.").arg(j),
                    tr("Novo perfil"), acoes);
}

void PaginaControles::perfisDoTeclado() {
    AcoesPerfis acoes;
    acoes.listar = [] {
        QList<QPair<QString, QString>> l;
        for (const QString &n : Ra::perfisTeclado()) l << qMakePair(n, QString());
        return l;
    };
    acoes.salvar = [](const QString &n, QString *e) { return !Ra::salvarPerfilTeclado(n, e).isEmpty(); };
    acoes.restaurar = [this](const QString &n, QString *e) {
        if (!Ra::restaurarPerfilTeclado(n, e)) return false;
        recarregar();
        emit teclasMudaram();
        return true;
    };
    acoes.renomear = [](const QString &a, const QString &b, QString *e) { return Ra::renomearPerfilTeclado(a, b, e); };
    acoes.excluir = [](const QString &n, QString *e) { return Ra::excluirPerfilTeclado(n, e); };
    gerenciarPerfis(this, tr("Perfis do teclado"),
                    tr("Um perfil do teclado guarda todas as teclas: jogadores 1 e 2 e os atalhos. "
                       "Os botões do controle não mudam."),
                    tr("Meu teclado"), acoes);
}
