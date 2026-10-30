// Clica duas vezes (mouse de verdade, via QtTest) em itens das listas de shaders e filtros.
// Use com HOME apontando para uma cópia da configuração: aplicar shader/filtro grava arquivos.
#include "janela.h"

#include <QApplication>
#include <QListWidget>
#include <QPushButton>
#include <QTest>
#include <QTreeWidget>
#include <cstdio>

static void cliqueDuplo(QAbstractItemView *v, const QModelIndex &i) {
    v->scrollTo(i);
    const QPoint p = v->visualRect(i).center();
    QTest::mouseClick(v->viewport(), Qt::LeftButton, {}, p);
    QTest::mouseDClick(v->viewport(), Qt::LeftButton, {}, p);
    QTest::qWait(100);
}

int main(int argc, char *argv[]) {
    setvbuf(stdout, nullptr, _IONBF, 0);
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("retroarch-menu"));
    QApplication::setApplicationName(QStringLiteral("retroarch-menu"));
    if (Ra::processoAberto()) {   // os cliques mandariam SET_SHADER etc. para o jogo aberto
        printf("Feche o RetroArch antes de rodar o teste.\n");
        return 2;
    }
    Janela j;
    j.show();
    QTest::qWait(200);
    auto *menu = j.findChildren<QListWidget *>().first();
    menu->setCurrentRow(3);   // Filtros
    QTreeWidget *shaders = nullptr;   // a página Núcleos também tem uma árvore
    for (QTreeWidget *t : j.findChildren<QTreeWidget *>())
        if (!t->findItems(QStringLiteral("Nenhum (imagem pura)"), Qt::MatchExactly).isEmpty()) shaders = t;
    if (!shaders) { printf("árvore de shaders não achada\n"); return 1; }
    int falhas = 0;
    for (const QString &alvo : {QStringLiteral("Nenhum (imagem pura)"), QStringLiteral("nearest"), QStringLiteral("Nenhum (imagem pura)")}) {
        const auto achados = shaders->findItems(alvo, Qt::MatchExactly | Qt::MatchRecursive);
        if (achados.isEmpty()) { printf("não achei %s\n", qPrintable(alvo)); ++falhas; continue; }
        cliqueDuplo(shaders, shaders->indexFromItem(achados.first()));
        printf("clique duplo em shader '%s': ok\n", qPrintable(alvo));
    }
    // Favoritar e desfavoritar pelo botão, com um shader de verdade selecionado.
    shaders->setCurrentItem(shaders->findItems(QStringLiteral("nearest"), Qt::MatchExactly | Qt::MatchRecursive).first());
    for (QPushButton *b : j.findChildren<QPushButton *>()) {
        if (b->text() != QLatin1String("Favoritar") || !b->isVisible()) continue;
        b->click(); QTest::qWait(50);
        printf("favoritar: botão agora '%s'\n", qPrintable(b->text()));
        b->click(); QTest::qWait(50);
        printf("desfavoritar: botão agora '%s'\n", qPrintable(b->text()));
        break;
    }
    auto *abas = shaders->parentWidget()->parentWidget()->parentWidget();
    if (auto *t = qobject_cast<QTabWidget *>(abas)) t->setCurrentIndex(1);
    QListWidget *filtros = nullptr;
    for (QListWidget *l : j.findChildren<QListWidget *>())
        if (l->count() && l->item(0)->text() == QLatin1String("Nenhum")) filtros = l;
    if (!filtros) { printf("lista de filtros não achada\n"); return 1; }
    QTest::qWait(100);
    cliqueDuplo(filtros, filtros->model()->index(0, 0));
    cliqueDuplo(filtros, filtros->model()->index(3, 0));
    printf("clique duplo em filtros: ok\n");
    printf("%s\n", falhas ? "FALHOU" : "TUDO OK");
    return falhas;
}
