#include "nucleos.h"
#include "retroarch.h"

#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QPushButton>
#include <QSet>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
const QString SERVIDOR = QStringLiteral("https://buildbot.libretro.com/nightly/linux/x86_64/latest/");
enum Coluna { Nome, Sistema, Situacao, Servidor };
enum Papel { Arquivo = Qt::UserRole, Instalado, NoServidor, TemAtualizacao };
} // namespace

PaginaNucleos::PaginaNucleos(QWidget *pai) : QWidget(pai), m_rede(new QNetworkAccessManager(this)) {
    auto *lay = new QVBoxLayout(this);
    auto *topo = new QHBoxLayout;
    m_busca = new QLineEdit;
    m_busca->setPlaceholderText(tr("Procurar (ex.: snes, psx, mega drive, dreamcast)…"));
    m_busca->setClearButtonEnabled(true);
    m_soInstalados = new QCheckBox(tr("Só os instalados"));
    m_recarregar = new QPushButton(QIcon::fromTheme(QStringLiteral("view-refresh")), tr("Recarregar lista"));
    topo->addWidget(m_busca, 1);
    topo->addWidget(m_soInstalados);
    topo->addWidget(m_recarregar);
    lay->addLayout(topo);

    m_lista = new QTreeWidget;
    m_lista->setHeaderLabels({tr("Núcleo"), tr("Sistema"), tr("Situação"), tr("No servidor")});
    m_lista->setRootIsDecorated(false);
    m_lista->setAlternatingRowColors(true);
    m_lista->header()->setSectionResizeMode(Nome, QHeaderView::Stretch);
    m_lista->header()->setSectionResizeMode(Sistema, QHeaderView::Stretch);
    m_lista->header()->setSectionResizeMode(Situacao, QHeaderView::ResizeToContents);
    m_lista->header()->setSectionResizeMode(Servidor, QHeaderView::ResizeToContents);
    lay->addWidget(m_lista, 1);

    auto *baixo = new QHBoxLayout;
    m_instalar = new QPushButton(QIcon::fromTheme(QStringLiteral("download")), tr("Instalar"));
    m_remover = new QPushButton(QIcon::fromTheme(QStringLiteral("edit-delete")), tr("Remover"));
    m_atualizarTodos = new QPushButton(QIcon::fromTheme(QStringLiteral("system-software-update")),
                                       tr("Atualizar todos os instalados"));
    for (QPushButton *b : {m_instalar, m_remover, m_atualizarTodos}) b->setMinimumHeight(36);
    baixo->addWidget(m_instalar);
    baixo->addWidget(m_remover);
    baixo->addStretch(1);
    baixo->addWidget(m_atualizarTodos);
    lay->addLayout(baixo);
    m_situacao = new QLabel;
    m_situacao->setWordWrap(true);
    lay->addWidget(m_situacao);

    connect(m_busca, &QLineEdit::textChanged, this, &PaginaNucleos::filtrar);
    connect(m_soInstalados, &QCheckBox::toggled, this, &PaginaNucleos::filtrar);
    connect(m_recarregar, &QPushButton::clicked, this, &PaginaNucleos::baixarLista);
    connect(m_lista, &QTreeWidget::currentItemChanged, this, &PaginaNucleos::atualizarBotoes);
    connect(m_lista, &QTreeWidget::itemActivated, m_instalar, &QPushButton::click);
    connect(m_instalar, &QPushButton::clicked, this, [this] {
        if (auto *it = m_lista->currentItem()) instalar({it->data(0, Arquivo).toString()});
    });
    connect(m_remover, &QPushButton::clicked, this, &PaginaNucleos::remover);
    connect(m_atualizarTodos, &QPushButton::clicked, this, [this] {
        QStringList l;
        for (int i = 0; i < m_lista->topLevelItemCount(); ++i)
            if (m_lista->topLevelItem(i)->data(0, TemAtualizacao).toBool()) l << m_lista->topLevelItem(i)->data(0, Arquivo).toString();
        instalar(l);
    });
}

void PaginaNucleos::mostrar() {
    if (m_listaPedida) return;
    m_listaPedida = true;
    preencher();   // os instalados aparecem logo; o resto quando a lista chegar
    baixarLista();
}

QString PaginaNucleos::pastaNucleos() const { return Ra::paraHost(Ra::valor(QStringLiteral("libretro_directory"))); }

void PaginaNucleos::baixarLista() {
    m_situacao->setText(tr("Baixando a lista de núcleos do libretro…"));
    m_recarregar->setEnabled(false);
    QNetworkReply *r = m_rede->get(QNetworkRequest(QUrl(SERVIDOR + QStringLiteral(".index-extended"))));
    connect(r, &QNetworkReply::finished, this, [this, r] {
        r->deleteLater();
        m_recarregar->setEnabled(true);
        if (r->error() != QNetworkReply::NoError) {
            m_situacao->setText(tr("Não consegui baixar a lista de núcleos: %1").arg(r->errorString()));
            return;
        }
        // Linhas: "2026-10-24 521e6850 mednafen_supergrafx_libretro.so.zip"
        m_remotos.clear();
        const QStringList linhas = QString::fromUtf8(r->readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &l : linhas) {
            const QStringList p = l.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (p.size() < 3 || !p[2].endsWith(QLatin1String(".so.zip"))) continue;
            m_remotos.insert(p[2].chopped(4), {QDate::fromString(p[0], Qt::ISODate), p[2]});
        }
        preencher();
    });
}

void PaginaNucleos::preencher() {
    const QString selecionado = m_lista->currentItem() ? m_lista->currentItem()->data(0, Arquivo).toString() : QString();
    m_lista->setSortingEnabled(false);
    m_lista->clear();

    const QDir pasta(pastaNucleos());
    const QString info = Ra::paraHost(Ra::valor(QStringLiteral("libretro_info_path")));
    QSet<QString> arquivos(m_remotos.keyBegin(), m_remotos.keyEnd());
    for (const QString &f : pasta.entryList({QStringLiteral("*_libretro.so")}, QDir::Files)) arquivos.insert(f);

    int instalados = 0, atualizacoes = 0;
    QTreeWidgetItem *escolher = nullptr;
    for (const QString &so : std::as_const(arquivos)) {
        Cfg i(info + QLatin1Char('/') + so.chopped(3) + QStringLiteral(".info"));
        i.carregar();
        const QFileInfo local(pasta.filePath(so));
        const Remoto remoto = m_remotos.value(so);
        const bool instalado = local.exists();
        const bool atualizar = instalado && remoto.data.isValid() && remoto.data > local.lastModified().date();
        instalados += instalado;
        atualizacoes += atualizar;

        auto *it = new QTreeWidgetItem(m_lista);
        it->setText(Nome, i.valor(QStringLiteral("display_name"), so));
        it->setText(Sistema, i.valor(QStringLiteral("systemname")));
        it->setText(Situacao, atualizar ? tr("Atualização disponível") : instalado ? tr("Instalado") : QString());
        it->setText(Servidor, remoto.data.isValid() ? QLocale().toString(remoto.data, QLocale::ShortFormat)
                              : m_remotos.isEmpty()  ? QStringLiteral("…")   // a lista ainda não chegou
                                                     : tr("não está lá"));
        it->setToolTip(Nome, so);
        it->setData(0, Arquivo, so);
        it->setData(0, Instalado, instalado);
        it->setData(0, NoServidor, remoto.data.isValid());
        it->setData(0, TemAtualizacao, atualizar);
        if (instalado) {
            QFont f = it->font(Nome);
            f.setBold(true);
            for (int c = 0; c < 4; ++c) it->setFont(c, f);
        }
        if (so == selecionado) escolher = it;
    }
    m_lista->setSortingEnabled(true);
    m_lista->sortByColumn(Nome, Qt::AscendingOrder);
    if (escolher) m_lista->setCurrentItem(escolher);
    filtrar();
    if (!m_remotos.isEmpty() && m_fila.isEmpty())
        m_situacao->setText(tr("%1 núcleos no servidor, %2 instalados, %3 com atualização. Pasta: %4")
                                .arg(m_remotos.size()).arg(instalados).arg(atualizacoes).arg(pasta.path()));
    m_atualizarTodos->setProperty("tem", atualizacoes > 0);
    atualizarBotoes();
}

void PaginaNucleos::filtrar() {
    const QString t = m_busca->text().trimmed();
    for (int i = 0; i < m_lista->topLevelItemCount(); ++i) {
        QTreeWidgetItem *it = m_lista->topLevelItem(i);
        const bool casa = t.isEmpty() || it->text(Nome).contains(t, Qt::CaseInsensitive)
                          || it->text(Sistema).contains(t, Qt::CaseInsensitive)
                          || it->data(0, Arquivo).toString().contains(t, Qt::CaseInsensitive);
        it->setHidden(!casa || (m_soInstalados->isChecked() && !it->data(0, Instalado).toBool()));
    }
}

void PaginaNucleos::atualizarBotoes() {
    const bool podeMexer = QFileInfo(pastaNucleos()).isWritable() && m_fila.isEmpty();
    auto *it = m_lista->currentItem();
    const bool instalado = it && it->data(0, Instalado).toBool();
    const bool noServidor = it && it->data(0, NoServidor).toBool();
    m_instalar->setText(!instalado ? tr("Instalar") : it->data(0, TemAtualizacao).toBool() ? tr("Atualizar") : tr("Reinstalar"));
    m_instalar->setEnabled(podeMexer && noServidor);
    m_remover->setEnabled(podeMexer && instalado);
    m_atualizarTodos->setEnabled(podeMexer && m_atualizarTodos->property("tem").toBool());
    if (!QFileInfo(pastaNucleos()).isWritable())
        m_situacao->setText(tr("A pasta de núcleos (%1) não pode ser alterada por aqui. No RetroArch do sistema "
                               "(Debian), os núcleos vêm do apt (pacotes libretro-*).").arg(pastaNucleos()));
}

void PaginaNucleos::instalar(const QStringList &arquivos) {
    if (arquivos.isEmpty()) return;
    const bool parado = m_fila.isEmpty();
    m_fila << arquivos;
    if (parado) proximo();
}

void PaginaNucleos::proximo() {
    if (m_fila.isEmpty()) {
        preencher();
        emit nucleosMudaram();
        return;
    }
    atualizarBotoes();
    const QString so = m_fila.first();
    QNetworkReply *r = m_rede->get(QNetworkRequest(QUrl(SERVIDOR + m_remotos.value(so).zip)));
    connect(r, &QNetworkReply::downloadProgress, this, [this, so](qint64 feito, qint64 total) {
        m_situacao->setText(tr("Baixando %1… %2%").arg(so).arg(total > 0 ? feito * 100 / total : 0));
    });
    connect(r, &QNetworkReply::finished, this, [this, r, so] {
        r->deleteLater();
        QString erro;
        if (r->error() != QNetworkReply::NoError) {
            erro = r->errorString();
        } else {
            // Extrai numa pasta ao lado e troca o arquivo de uma vez: um RetroArch aberto com esse
            // núcleo continua com o antigo na memória, sem ver um arquivo pela metade.
            const QString pasta = pastaNucleos();
            QTemporaryDir tmp(pasta + QStringLiteral("/.baixando-XXXXXX"));
            QFile zip(tmp.filePath(QStringLiteral("nucleo.zip")));
            QProcess unzip;
            if (!tmp.isValid() || !zip.open(QIODevice::WriteOnly) || zip.write(r->readAll()) < 0) {
                erro = tr("não consegui gravar em %1").arg(pasta);
            } else {
                zip.close();
                unzip.start(QStringLiteral("unzip"), {QStringLiteral("-oq"), zip.fileName(), QStringLiteral("-d"), tmp.path()});
                const QString novo = tmp.filePath(so);
                if (!unzip.waitForFinished(120000) || unzip.exitCode() != 0 || !QFileInfo::exists(novo)) {
                    erro = tr("o arquivo baixado não abriu (unzip)");
                } else {
                    const QString destino = pasta + QLatin1Char('/') + so;
                    QFile::remove(destino);
                    if (!QFile::rename(novo, destino)) erro = tr("não consegui pôr o núcleo em %1").arg(pasta);
                    // A data do arquivo vem de dentro do zip; marca agora para a comparação com o servidor.
                    QFile f(destino);
                    if (f.open(QIODevice::ReadWrite)) f.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
                }
            }
        }
        m_fila.removeFirst();
        if (!erro.isEmpty()) {
            m_fila.clear();
            preencher();
            QMessageBox::warning(this, tr("Núcleos"), tr("Falhou ao instalar %1: %2").arg(so, erro));
            return;
        }
        proximo();
    });
}

void PaginaNucleos::remover() {
    auto *it = m_lista->currentItem();
    if (!it || !it->data(0, Instalado).toBool()) return;
    const QString so = it->data(0, Arquivo).toString();
    if (QMessageBox::question(this, tr("Núcleos"),
                              tr("Remover “%1”?\nSaves e estados feitos com ele continuam guardados.").arg(it->text(Nome)))
        != QMessageBox::Yes)
        return;
    if (!QFile::remove(pastaNucleos() + QLatin1Char('/') + so)) {
        QMessageBox::warning(this, tr("Núcleos"), tr("Não consegui remover %1.").arg(so));
        return;
    }
    preencher();
    emit nucleosMudaram();
}
