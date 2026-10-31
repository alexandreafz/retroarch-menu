#include "pistola.h"
#include "controles.h"
#include "retroarch.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace {

struct AcaoPistola {
    const char *id;
    const char *rotulo;
    const char *dica;
};

// O Beetle Saturn lê da pistola só o gatilho, o Start e o tiro fora da tela (recarregar).
const QList<AcaoPistola> ACOES = {
    {"gun_trigger", "Gatilho", "Atira onde o mouse está apontando."},
    {"gun_offscreen_shot", "Recarregar",
     "Atira fora da tela, que é como se recarrega nos jogos de pistola (Virtua Cop, Die Hard Arcade…)."},
    {"gun_start", "Start", "O botão Start que fica na pistola."},
};

const QString PREFIXO = QStringLiteral("input_player1_");
const QString OPCAO_MIRA = QStringLiteral("beetle_saturn_virtuagun_crosshair");
const QString OPCAO_COR = QStringLiteral("beetle_saturn_crosshair_color_p1");
const QString OPCAO_ENTRADA = QStringLiteral("beetle_saturn_virtuagun_input");
const QStringList NUCLEOS_SATURN = {QStringLiteral("Beetle Saturn"), QStringLiteral("Yabause"),
                                    QStringLiteral("Kronos"), QStringLiteral("YabaSanshiro")};

bool vazio(const QString &v) { return v.isEmpty() || v == QLatin1String("nul"); }

QString textoMouse(const QString &b) {
    static const QHash<QString, QString> nomes = {
        {QStringLiteral("1"), QObject::tr("Botão esquerdo")},
        {QStringLiteral("2"), QObject::tr("Botão direito")},
        {QStringLiteral("3"), QObject::tr("Botão do meio")},
        {QStringLiteral("4"), QObject::tr("Botão lateral (voltar)")},
        {QStringLiteral("5"), QObject::tr("Botão lateral (avançar)")},
        {QStringLiteral("wu"), QObject::tr("Roda para cima")},
        {QStringLiteral("wd"), QObject::tr("Roda para baixo")},
        {QStringLiteral("whu"), QObject::tr("Roda para a esquerda")},
        {QStringLiteral("whd"), QObject::tr("Roda para a direita")},
    };
    if (vazio(b)) return QStringLiteral("—");
    return nomes.value(b, QObject::tr("Botão %1").arg(b));
}

QString nomeTipo(int dispositivo) {
    return dispositivo == Ra::STUNNER ? QObject::tr("Stunner (EUA)") : QObject::tr("Virtua Gun (Japão)");
}

/** O .so do Beetle Saturn instalado, ou "". */
QString coreSaturn() {
    for (const Core &c : Ra::cores())
        if (c.nome == Ra::NUCLEO_SATURN) return c.arquivo;
    return {};
}

} // namespace

// ---------------------------------------------------------------- diálogo do mouse

DialogoMouse::DialogoMouse(const QString &acao, QWidget *pai) : QDialog(pai) {
    setWindowTitle(acao);
    auto *lay = new QVBoxLayout(this);
    auto *alvo = new QLabel(tr("Clique aqui com o botão do mouse para <b>%1</b>…<br><br>"
                               "(ou gire a roda)").arg(acao.toHtmlEscaped()));
    alvo->setAlignment(Qt::AlignCenter);
    alvo->setMinimumSize(360, 140);
    alvo->setFrameShape(QFrame::StyledPanel);
    alvo->setContextMenuPolicy(Qt::NoContextMenu);
    lay->addWidget(alvo);
    auto *botoes = new QDialogButtonBox;
    auto *limpar = botoes->addButton(tr("Limpar"), QDialogButtonBox::ResetRole);
    auto *cancelar = botoes->addButton(QDialogButtonBox::Cancel);
    lay->addWidget(botoes);
    connect(limpar, &QPushButton::clicked, this, [this] {
        m_botao.clear();
        accept();
    });
    connect(cancelar, &QPushButton::clicked, this, &QDialog::reject);
}

void DialogoMouse::mousePressEvent(QMouseEvent *e) {
    static const QHash<int, QString> botoes = {
        {Qt::LeftButton, QStringLiteral("1")},   {Qt::RightButton, QStringLiteral("2")},
        {Qt::MiddleButton, QStringLiteral("3")}, {Qt::BackButton, QStringLiteral("4")},
        {Qt::ForwardButton, QStringLiteral("5")},
    };
    const QString b = botoes.value(int(e->button()));
    if (b.isEmpty()) return;
    m_botao = b;
    accept();
}

void DialogoMouse::wheelEvent(QWheelEvent *e) {
    const QPoint d = e->angleDelta();
    if (d.y()) m_botao = d.y() > 0 ? QStringLiteral("wu") : QStringLiteral("wd");
    else if (d.x()) m_botao = d.x() > 0 ? QStringLiteral("whu") : QStringLiteral("whd");
    else return;
    accept();
}

// ---------------------------------------------------------------- aba

PaginaPistola::PaginaPistola(QWidget *pai) : QWidget(pai) {
    auto *lay = new QVBoxLayout(this);
    auto *intro = new QLabel(tr("Jogos de pistola do Saturn (Virtua Cop, Virtua Cop 2, Die Hard Arcade, "
                                "House of the Dead…) com o <b>mouse</b> como pistola do jogador 1, no núcleo "
                                "<b>Beetle Saturn</b> (o Yabause não tem pistola). A pistola é ligada jogo a jogo: "
                                "os outros jogos continuam com o controle."));
    intro->setWordWrap(true);
    lay->addWidget(intro);

    // --- jogos
    auto *grupoJogos = new QGroupBox(tr("Jogos com a pistola ligada"));
    auto *layJogos = new QVBoxLayout(grupoJogos);
    m_jogos = new QListWidget;
    m_jogos->setMinimumHeight(90);
    layJogos->addWidget(m_jogos, 1);
    auto *linhaTipo = new QHBoxLayout;
    linhaTipo->addWidget(new QLabel(tr("Tipo de pistola:")));
    m_tipo = new QComboBox;
    m_tipo->addItem(nomeTipo(Ra::VIRTUA_GUN), Ra::VIRTUA_GUN);
    m_tipo->addItem(nomeTipo(Ra::STUNNER), Ra::STUNNER);
    m_tipo->setToolTip(tr("As duas funcionam igual no emulador. Use a Virtua Gun em jogos japoneses e a Stunner "
                          "em jogos americanos e europeus; se um jogo não reconhecer a pistola, troque."));
    linhaTipo->addWidget(m_tipo);
    linhaTipo->addStretch(1);
    layJogos->addLayout(linhaTipo);
    auto *linhaBotoes = new QHBoxLayout;
    auto *aberto = new QPushButton(QIcon::fromTheme(QStringLiteral("media-playback-start")), tr("Ligar no jogo aberto"));
    aberto->setToolTip(tr("Liga a pistola no jogo de Saturn aberto agora no RetroArch."));
    auto *outro = new QPushButton(QIcon::fromTheme(QStringLiteral("document-open")), tr("Ligar em outro jogo…"));
    outro->setToolTip(tr("Escolha o arquivo do jogo (.cue, .chd…)."));
    m_trocar = new QPushButton(QIcon::fromTheme(QStringLiteral("view-refresh")), tr("Trocar o tipo"));
    m_trocar->setToolTip(tr("Passa o jogo escolhido na lista para o tipo de pistola selecionado acima."));
    m_desativar = new QPushButton(QIcon::fromTheme(QStringLiteral("edit-delete")), tr("Desligar"));
    m_desativar->setToolTip(tr("O jogo escolhido na lista volta a usar o controle."));
    linhaBotoes->addWidget(aberto);
    linhaBotoes->addWidget(outro);
    linhaBotoes->addWidget(m_trocar);
    linhaBotoes->addWidget(m_desativar);
    linhaBotoes->addStretch(1);
    layJogos->addLayout(linhaBotoes);
    lay->addWidget(grupoJogos, 1);
    connect(aberto, &QPushButton::clicked, this, &PaginaPistola::ativarNoJogoAberto);
    connect(outro, &QPushButton::clicked, this, &PaginaPistola::ativarEmOutroJogo);
    connect(m_trocar, &QPushButton::clicked, this, &PaginaPistola::trocarTipo);
    connect(m_desativar, &QPushButton::clicked, this, &PaginaPistola::desativar);
    connect(m_jogos, &QListWidget::currentItemChanged, this, [this](QListWidgetItem *it) {
        m_trocar->setEnabled(it);
        m_desativar->setEnabled(it);
        if (it) m_tipo->setCurrentIndex(m_tipo->findData(it->data(Qt::UserRole + 1)));
    });

    // --- botões
    auto *grupoBotoes = new QGroupBox(tr("Botões da pistola (jogador 1, valem em todos os jogos com pistola)"));
    auto *layBotoes = new QVBoxLayout(grupoBotoes);
    m_botoes = new QTableWidget(int(ACOES.size()), 4);
    m_botoes->setHorizontalHeaderLabels({tr("Ação"), tr("Mouse"), tr("Teclado"), tr("Controle")});
    m_botoes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_botoes->verticalHeader()->hide();
    m_botoes->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_botoes->setSelectionMode(QAbstractItemView::SingleSelection);
    m_botoes->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_botoes->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    layBotoes->addWidget(m_botoes);
    auto *nota = new QLabel(tr("A mira segue o mouse. Clique duas vezes (ou Enter) numa célula para trocar. "
                               "Em janela, um tiro com o mouse fora da janela também recarrega; em tela cheia "
                               "fica mais fácil mirar."));
    nota->setWordWrap(true);
    layBotoes->addWidget(nota);
    lay->addWidget(grupoBotoes);
    connect(m_botoes, &QTableWidget::cellActivated, this, &PaginaPistola::editar);
    connect(m_botoes, &QTableWidget::cellDoubleClicked, this, &PaginaPistola::editar);

    // --- mira
    auto *grupoMira = new QGroupBox(tr("Mira na tela"));
    auto *form = new QFormLayout(grupoMira);
    form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
    m_mira = new QComboBox;
    m_mira->addItem(tr("Cruz"), QStringLiteral("Cross"));
    m_mira->addItem(tr("Ponto"), QStringLiteral("Dot"));
    m_mira->addItem(tr("Sem mira"), QStringLiteral("Off"));
    m_corMira = new QComboBox;
    const QList<QPair<QString, QString>> cores = {
        {tr("Vermelha"), QStringLiteral("red")},   {tr("Azul"), QStringLiteral("blue")},
        {tr("Verde"), QStringLiteral("green")},    {tr("Laranja"), QStringLiteral("orange")},
        {tr("Amarela"), QStringLiteral("yellow")}, {tr("Ciano"), QStringLiteral("cyan")},
        {tr("Rosa"), QStringLiteral("pink")},      {tr("Roxa"), QStringLiteral("purple")},
        {tr("Preta"), QStringLiteral("black")},    {tr("Branca"), QStringLiteral("white")},
    };
    for (const auto &c : cores) m_corMira->addItem(c.first, c.second);
    form->addRow(tr("Desenho:"), m_mira);
    form->addRow(tr("Cor:"), m_corMira);
    lay->addWidget(grupoMira);
    const auto gravarOpcao = [this](const QString &chave, const QString &valor) {
        QString erro;
        if (!Ra::definirOpcaoNucleo(Ra::NUCLEO_SATURN, chave, valor, &erro))
            QMessageBox::warning(this, tr("Pistola"), erro);
    };
    connect(m_mira, &QComboBox::activated, this,
            [=, this] { gravarOpcao(OPCAO_MIRA, m_mira->currentData().toString()); });
    connect(m_corMira, &QComboBox::activated, this,
            [=, this] { gravarOpcao(OPCAO_COR, m_corMira->currentData().toString()); });

    recarregar();
}

void PaginaPistola::showEvent(QShowEvent *e) {
    QWidget::showEvent(e);
    recarregar();
}

void PaginaPistola::recarregar() {
    // jogos
    const QString escolhido = m_jogos->currentItem() ? m_jogos->currentItem()->data(Qt::UserRole).toString() : QString();
    m_jogos->clear();
    const QHash<QString, int> jogos = Ra::jogosComPistolaSaturn();
    QStringList nomes = jogos.keys();
    std::sort(nomes.begin(), nomes.end(), [](const QString &a, const QString &b) { return a.localeAwareCompare(b) < 0; });
    for (const QString &n : std::as_const(nomes)) {
        auto *it = new QListWidgetItem(tr("%1 — %2").arg(n, nomeTipo(jogos[n])), m_jogos);
        it->setData(Qt::UserRole, n);
        it->setData(Qt::UserRole + 1, jogos[n]);
        if (n == escolhido) m_jogos->setCurrentItem(it);
    }
    m_trocar->setEnabled(m_jogos->currentItem());
    m_desativar->setEnabled(m_jogos->currentItem());

    // botões
    for (int i = 0; i < ACOES.size(); ++i) {
        const QString chave = PREFIXO + QLatin1String(ACOES[i].id);
        auto *a = new QTableWidgetItem(tr(ACOES[i].rotulo));
        a->setData(Qt::UserRole, chave);
        a->setToolTip(tr(ACOES[i].dica));
        m_botoes->setItem(i, 0, a);
        m_botoes->setItem(i, 1, new QTableWidgetItem(textoMouse(Ra::valor(chave + QStringLiteral("_mbtn")))));
        const QString tecla = Ra::valor(chave);
        m_botoes->setItem(i, 2, new QTableWidgetItem(vazio(tecla) ? QStringLiteral("—") : tecla));
        const QString controle =
            textoDoControle(Ra::valor(chave + QStringLiteral("_btn")), Ra::valor(chave + QStringLiteral("_axis")));
        m_botoes->setItem(i, 3, new QTableWidgetItem(controle.isEmpty() ? QStringLiteral("—") : controle));
    }

    // mira
    const int m = m_mira->findData(Ra::opcaoNucleo(Ra::NUCLEO_SATURN, OPCAO_MIRA, QStringLiteral("Cross")));
    m_mira->setCurrentIndex(qMax(0, m));
    const int c = m_corMira->findData(Ra::opcaoNucleo(Ra::NUCLEO_SATURN, OPCAO_COR, QStringLiteral("red")));
    m_corMira->setCurrentIndex(qMax(0, c));
}

void PaginaPistola::ativar(const QString &caminhoJogo, const QString &nomeJogo, const QString &coreAtual) {
    const int tipo = m_tipo->currentData().toInt();
    QString erro;
    if (!Ra::definirPistolaSaturn(nomeJogo, tipo, &erro)
        || !Ra::definirOpcaoNucleo(Ra::NUCLEO_SATURN, OPCAO_ENTRADA, QStringLiteral("Lightgun"), &erro)) {
        QMessageBox::warning(this, tr("Pistola"), erro);
        return;
    }
    // Sem nenhum botão, a pistola não atira: começa com o padrão do RetroArch (esquerdo atira, direito recarrega).
    QHash<QString, QString> padrao;
    if (vazio(Ra::valor(PREFIXO + QStringLiteral("gun_trigger_mbtn"))))
        padrao[PREFIXO + QStringLiteral("gun_trigger_mbtn")] = QStringLiteral("1");
    if (vazio(Ra::valor(PREFIXO + QStringLiteral("gun_offscreen_shot_mbtn"))))
        padrao[PREFIXO + QStringLiteral("gun_offscreen_shot_mbtn")] = QStringLiteral("2");
    if (vazio(Ra::valor(PREFIXO + QStringLiteral("gun_start_mbtn"))))
        padrao[PREFIXO + QStringLiteral("gun_start_mbtn")] = QStringLiteral("3");
    // Com a pistola na porta 1, o Start do controle e o do teclado param de valer no jogo: o Start da
    // pistola passa a ser também a tecla e o botão do Start do jogador 1 (sem eles não dá nem para começar).
    if (vazio(Ra::valor(PREFIXO + QStringLiteral("gun_start")))) {
        const QString tecla = Ra::valor(PREFIXO + QStringLiteral("start"));
        if (!vazio(tecla)) padrao[PREFIXO + QStringLiteral("gun_start")] = tecla;
    }
    if (vazio(Ra::valor(PREFIXO + QStringLiteral("gun_start_btn")))) {
        QString botao = Ra::valor(PREFIXO + QStringLiteral("start_btn"));
        if (vazio(botao)) {   // "Automático": o do perfil do controle ligado
            LeitorControles leitor;
            const QList<LeitorControles::Info> ligados = leitor.dispositivos();
            if (!ligados.isEmpty()) {
                const auto &c = ligados.first();
                botao = Ra::bindsDoControle(c.nome, c.vendor, c.produto).value(QStringLiteral("input_start_btn"));
            }
        }
        if (!vazio(botao)) padrao[PREFIXO + QStringLiteral("gun_start_btn")] = botao;
    }
    if (!padrao.isEmpty()) Ra::definir(padrao);

    QStringList avisos;
    const QString beetle = coreSaturn();
    if (beetle.isEmpty()) {
        avisos << tr("O núcleo Beetle Saturn não está instalado: instale-o na página Núcleos.");
    } else if (!caminhoJogo.isEmpty() && coreAtual != Ra::NUCLEO_SATURN) {
        // O menu lembra o núcleo por pasta: passa a abrir os jogos desta pasta no Beetle Saturn.
        QSettings().setValue(QStringLiteral("cores/") + QFileInfo(caminhoJogo).absolutePath(), beetle);
        avisos << (coreAtual.isEmpty()
                       ? tr("Os jogos desta pasta passam a abrir no Beetle Saturn pelo menu.")
                       : tr("Este jogo abria no %1; os jogos desta pasta passam a abrir no Beetle Saturn pelo menu.")
                             .arg(coreAtual));
    }
    const Status st = Ra::status();
    if (st.temJogo() && st.jogo == nomeJogo)
        avisos << tr("Vale na próxima vez que o jogo for aberto: feche e abra o jogo de novo.");
    else
        avisos << tr("Vale na próxima vez que o jogo for aberto.");
    recarregar();
    for (int i = 0; i < m_jogos->count(); ++i)
        if (m_jogos->item(i)->data(Qt::UserRole).toString() == nomeJogo) m_jogos->setCurrentRow(i);
    QMessageBox::information(this, tr("Pistola"),
                             tr("Pistola %1 ligada em “%2”.\n\n%3").arg(nomeTipo(tipo), nomeJogo, avisos.join(QStringLiteral("\n"))));
}

void PaginaPistola::ativarNoJogoAberto() {
    const Status st = Ra::status();
    if (!st.temJogo()) {
        QMessageBox::information(this, tr("Pistola"),
                                 tr("Nenhum jogo aberto no RetroArch. Abra o jogo ou use “Ligar em outro jogo…”."));
        return;
    }
    QString caminho, core;
    const QList<ItemHistorico> hist = Ra::historico();
    for (const ItemHistorico &h : hist) {
        if (QFileInfo(h.jogo).completeBaseName() == st.jogo) {
            caminho = h.jogo;
            core = Ra::coreDoArquivo(h.core).nome;
            break;
        }
    }
    if (!core.isEmpty() && !NUCLEOS_SATURN.contains(core)) {
        QMessageBox::warning(this, tr("Pistola"),
                             tr("O jogo aberto (“%1”, no %2) não é de Saturn.").arg(st.jogo, core));
        return;
    }
    ativar(Ra::paraHost(caminho), st.jogo, core);
}

void PaginaPistola::ativarEmOutroJogo() {
    QSettings conf;
    QString pasta = conf.value(QStringLiteral("pistola/pasta")).toString();
    if (pasta.isEmpty()) pasta = Ra::paraHost(Ra::valor(QStringLiteral("rgui_browser_directory")));
    const QString arq = QFileDialog::getOpenFileName(this, tr("Jogo de Saturn com pistola"), pasta,
                                                     tr("Jogos de Saturn (*.cue *.chd *.ccd *.toc *.m3u);;Todos (*)"));
    if (arq.isEmpty()) return;
    const QFileInfo fi(arq);
    conf.setValue(QStringLiteral("pistola/pasta"), fi.absolutePath());
    const QString coreDaPasta = conf.value(QStringLiteral("cores/") + fi.absolutePath()).toString();
    ativar(arq, fi.completeBaseName(), coreDaPasta.isEmpty() ? QString() : Ra::coreDoArquivo(coreDaPasta).nome);
}

void PaginaPistola::trocarTipo() {
    QListWidgetItem *it = m_jogos->currentItem();
    if (!it) return;
    QString erro;
    if (!Ra::definirPistolaSaturn(it->data(Qt::UserRole).toString(), m_tipo->currentData().toInt(), &erro))
        QMessageBox::warning(this, tr("Pistola"), erro);
    recarregar();
}

void PaginaPistola::desativar() {
    QListWidgetItem *it = m_jogos->currentItem();
    if (!it) return;
    const QString nome = it->data(Qt::UserRole).toString();
    if (QMessageBox::question(this, tr("Pistola"), tr("Desligar a pistola em “%1”? O jogo volta a usar o controle.").arg(nome))
        != QMessageBox::Yes)
        return;
    QString erro;
    if (!Ra::definirPistolaSaturn(nome, 0, &erro)) QMessageBox::warning(this, tr("Pistola"), erro);
    recarregar();
}

void PaginaPistola::editar(int linha, int coluna) {
    if (coluna == 0) coluna = 1;
    const QString chave = m_botoes->item(linha, 0)->data(Qt::UserRole).toString();
    const QString acao = tr("Pistola: %1").arg(m_botoes->item(linha, 0)->text());
    const QString nul = QStringLiteral("nul");
    QHash<QString, QString> v;
    if (coluna == 1) {
        DialogoMouse d(acao, this);
        if (d.exec() != QDialog::Accepted) return;
        v[chave + QStringLiteral("_mbtn")] = d.botao().isEmpty() ? nul : d.botao();
    } else {
        DialogoCaptura d(coluna == 3, acao, this);
        if (d.exec() != QDialog::Accepted) return;
        const bool limpar = d.tipo() == QLatin1String("limpar");
        if (coluna == 2) {
            if (!limpar) {
                QStringList outros = Ra::usosDaTecla(d.valor());
                outros.removeAll(chave);
                QStringList nomes;
                for (const QString &o : std::as_const(outros)) nomes << QStringLiteral("• ") + rotuloDaAcao(o);
                if (!nomes.isEmpty()
                    && QMessageBox::question(this, tr("Tecla em uso"),
                                             tr("A tecla “%1” já é usada em:\n%2\n\nUsar também aqui? As duas ações vão "
                                                "acontecer juntas quando você apertar.")
                                                 .arg(d.valor(), nomes.join(QLatin1Char('\n'))))
                           != QMessageBox::Yes)
                    return;
            }
            v[chave] = limpar ? nul : d.valor();
        } else {
            v[chave + QStringLiteral("_btn")] = limpar || d.botao().isEmpty() ? nul : d.botao();
            v[chave + QStringLiteral("_axis")] = limpar || d.eixo().isEmpty() ? nul : d.eixo();
        }
    }
    Ra::definir(v);
    recarregar();
}
