#include "esquemas.h"
#include "controles.h"
#include "retroarch.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

#include <cmath>
#include <functional>
#include <tuple>

namespace {

// Desenho em 400x260 unidades, escalado para o tamanho do widget.
constexpr double LARG = 400, ALT = 260;
const QColor VERDE(64, 230, 64);

enum Forma { Circulo, Retangulo, Pilula };

struct Botao {
    QString rotulo;    // escrito no botão
    QString id;        // ação do RetroPad no RetroArch ("b", "l2", "r_y_minus"…); vazio = só enfeite
    Forma forma;
    QRectF r;
    QColor cor;
    QColor corTexto;
    char lado;         // onde vai a etiqueta da tecla: 'a'cima, 'b'aixo, 'e'squerda, 'd'ireita
};

struct Analogico {
    QPointF c;
    double raio;
    QString x, y;      // "l" ou "r": usa l_x_minus/l_x_plus e l_y_minus/l_y_plus
    QString clique;    // "l3"/"r3" ou vazio
    char lado;
};

struct Console {
    QString nome;
    QString nucleo;
    std::function<void(QPainter &)> corpo;
    QList<Botao> botoes;
    QList<Analogico> analogicos;
};

Botao circ(const QString &rot, const QString &id, double x, double y, double raio, QColor cor, QColor texto, char lado) {
    return {rot, id, Circulo, QRectF(x - raio, y - raio, 2 * raio, 2 * raio), cor, texto, lado};
}

Botao ret(const QString &rot, const QString &id, double x, double y, double l, double a, QColor cor, QColor texto, char lado,
          Forma f = Pilula) {
    return {rot, id, f, QRectF(x, y, l, a), cor, texto, lado};
}

/** Direcional em cruz: os quatro braços e o centro (enfeite). */
QList<Botao> cruz(double cx, double cy, double braco, double largura, QColor cor) {
    const double m = largura / 2;
    return {
        {QStringLiteral("▲"), QStringLiteral("up"), Retangulo, QRectF(cx - m, cy - m - braco, largura, braco), cor, Qt::white, 'a'},
        {QStringLiteral("▼"), QStringLiteral("down"), Retangulo, QRectF(cx - m, cy + m, largura, braco), cor, Qt::white, 'b'},
        {QStringLiteral("◀"), QStringLiteral("left"), Retangulo, QRectF(cx - m - braco, cy - m, braco, largura), cor, Qt::white, 'e'},
        {QStringLiteral("▶"), QStringLiteral("right"), Retangulo, QRectF(cx + m, cy - m, braco, largura), cor, Qt::white, 'd'},
        {QString(), QString(), Retangulo, QRectF(cx - m, cy - m, largura, largura), cor, Qt::white, 'b'},
    };
}

void preencher(QPainter &p, const QPainterPath &c, QColor cor) {
    p.setPen(QPen(cor.darker(160), 1.2));
    p.setBrush(cor);
    QPainterPath unido = c;
    unido.setFillRule(Qt::WindingFill);   // une as partes (sem isso o que se sobrepõe vira buraco)
    p.drawPath(unido.simplified());
}

QPainterPath arred(double x, double y, double l, double a, double raio) {
    QPainterPath c;
    c.addRoundedRect(QRectF(x, y, l, a), raio, raio);
    return c;
}

QPainterPath elipse(double x, double y, double l, double a) {
    QPainterPath c;
    c.addEllipse(QRectF(x, y, l, a));
    return c;
}

const QList<Console> &consoles() {
    static const QList<Console> lista = [] {
        const QColor escuro(70, 70, 82), cinza(135, 135, 148), claro(205, 205, 212);
        QList<Console> l;

        Console md{QStringLiteral("Mega Drive (6 botões)"), QStringLiteral("Genesis Plus GX"),
                   [](QPainter &p) {
                       preencher(p, arred(40, 50, 320, 150, 75), QColor(45, 45, 52));
                       preencher(p, elipse(65, 80, 90, 90), QColor(62, 62, 72));
                   }, {}, {}};
        md.botoes << cruz(110, 125, 22, 18, QColor(30, 30, 36));
        md.botoes << circ(QStringLiteral("X"), QStringLiteral("l"), 250, 95, 10, cinza, Qt::white, 'a')
                  << circ(QStringLiteral("Y"), QStringLiteral("x"), 282, 90, 10, cinza, Qt::white, 'a')
                  << circ(QStringLiteral("Z"), QStringLiteral("r"), 314, 85, 10, cinza, Qt::white, 'a')
                  << circ(QStringLiteral("A"), QStringLiteral("y"), 255, 137, 14, QColor(25, 25, 30), Qt::white, 'b')
                  << circ(QStringLiteral("B"), QStringLiteral("b"), 289, 132, 14, QColor(25, 25, 30), Qt::white, 'b')
                  << circ(QStringLiteral("C"), QStringLiteral("a"), 323, 127, 14, QColor(25, 25, 30), Qt::white, 'b')
                  << ret(QStringLiteral("MODE"), QStringLiteral("select"), 180, 70, 40, 10, cinza, Qt::white, 'a')
                  << ret(QStringLiteral("START"), QStringLiteral("start"), 180, 150, 42, 12, cinza, Qt::white, 'b');
        l << md;

        Console snes{QStringLiteral("Super Nintendo"), QStringLiteral("bsnes"),
                     [claro](QPainter &p) {
                         QPainterPath c = elipse(40, 55, 150, 150);
                         c.addPath(elipse(210, 55, 150, 150));
                         c.addRect(115, 75, 170, 110);
                         preencher(p, c, claro);
                     }, {}, {}};
        snes.botoes << ret(QStringLiteral("L"), QStringLiteral("l"), 55, 38, 100, 16, QColor(160, 160, 170), Qt::white, 'a')
                    << ret(QStringLiteral("R"), QStringLiteral("r"), 245, 38, 100, 16, QColor(160, 160, 170), Qt::white, 'a');
        snes.botoes << cruz(115, 130, 22, 18, escuro);
        snes.botoes << ret(QStringLiteral("SELECT"), QStringLiteral("select"), 158, 165, 34, 10, escuro, Qt::white, 'b')
                    << ret(QStringLiteral("START"), QStringLiteral("start"), 205, 165, 34, 10, escuro, Qt::white, 'b')
                    << circ(QStringLiteral("X"), QStringLiteral("x"), 285, 95, 16, QColor(60, 80, 200), Qt::white, 'a')
                    << circ(QStringLiteral("A"), QStringLiteral("a"), 320, 130, 16, QColor(200, 40, 50), Qt::white, 'd')
                    << circ(QStringLiteral("B"), QStringLiteral("b"), 285, 165, 16, QColor(225, 180, 30), Qt::white, 'b')
                    << circ(QStringLiteral("Y"), QStringLiteral("y"), 250, 130, 16, QColor(40, 150, 70), Qt::white, 'e');
        l << snes;

        Console n64{QStringLiteral("Nintendo 64"), QStringLiteral("Mupen64Plus-Next"),
                    [](QPainter &p) {
                        QPainterPath c = arred(30, 55, 340, 85, 40);
                        c.addPath(arred(45, 100, 62, 105, 30));
                        c.addPath(arred(169, 110, 62, 100, 30));
                        c.addPath(arred(293, 100, 62, 105, 30));
                        preencher(p, c, QColor(175, 175, 185));
                    }, {}, {}};
        n64.botoes << ret(QStringLiteral("L"), QStringLiteral("l"), 55, 38, 80, 14, escuro, Qt::white, 'a')
                   << ret(QStringLiteral("R"), QStringLiteral("r"), 265, 38, 80, 14, escuro, Qt::white, 'a');
        n64.botoes << cruz(92, 98, 18, 14, escuro);
        n64.botoes << circ(QStringLiteral("S"), QStringLiteral("start"), 200, 92, 9, QColor(200, 30, 40), Qt::white, 'a')
                   << ret(QStringLiteral("Z"), QStringLiteral("l2"), 185, 200, 30, 14, escuro, Qt::white, 'b', Retangulo)
                   << circ(QStringLiteral("B"), QStringLiteral("y"), 280, 112, 12, QColor(30, 150, 70), Qt::white, 'e')
                   << circ(QStringLiteral("A"), QStringLiteral("b"), 302, 142, 14, QColor(50, 80, 210), Qt::white, 'b')
                   << circ(QStringLiteral("▲"), QStringLiteral("r_y_minus"), 330, 68, 9, QColor(230, 190, 20), Qt::white, 'a')
                   << circ(QStringLiteral("▼"), QStringLiteral("r_y_plus"), 330, 104, 9, QColor(230, 190, 20), Qt::white, 'd')
                   << circ(QStringLiteral("◀"), QStringLiteral("r_x_minus"), 312, 86, 9, QColor(230, 190, 20), Qt::white, 'a')
                   << circ(QStringLiteral("▶"), QStringLiteral("r_x_plus"), 348, 86, 9, QColor(230, 190, 20), Qt::white, 'd');
        n64.analogicos << Analogico{QPointF(200, 150), 20, QStringLiteral("l"), QStringLiteral("l"), QString(), 'e'};
        l << n64;

        const QColor fundoPs(50, 50, 60);
        Console ps1{QStringLiteral("PlayStation"), QStringLiteral("PCSX ReARMed"),
                    [](QPainter &p) {
                        QPainterPath c = arred(45, 62, 310, 85, 40);
                        c.addPath(elipse(50, 100, 95, 115));
                        c.addPath(elipse(255, 100, 95, 115));
                        preencher(p, c, QColor(195, 195, 205));
                    }, {}, {}};
        ps1.botoes << ret(QStringLiteral("L2"), QStringLiteral("l2"), 65, 28, 80, 12, cinza, Qt::white, 'e')
                   << ret(QStringLiteral("L1"), QStringLiteral("l"), 65, 44, 80, 12, cinza, Qt::white, 'e')
                   << ret(QStringLiteral("R2"), QStringLiteral("r2"), 255, 28, 80, 12, cinza, Qt::white, 'd')
                   << ret(QStringLiteral("R1"), QStringLiteral("r"), 255, 44, 80, 12, cinza, Qt::white, 'd');
        ps1.botoes << cruz(100, 103, 18, 14, escuro);
        ps1.botoes << ret(QStringLiteral("SEL"), QStringLiteral("select"), 160, 100, 28, 9, escuro, Qt::white, 'a')
                   << ret(QStringLiteral("START"), QStringLiteral("start"), 212, 100, 28, 9, escuro, Qt::white, 'a')
                   << circ(QStringLiteral("△"), QStringLiteral("x"), 300, 78, 12, fundoPs, QColor(60, 200, 130), 'e')
                   << circ(QStringLiteral("○"), QStringLiteral("a"), 328, 104, 12, fundoPs, QColor(240, 80, 80), 'd')
                   << circ(QStringLiteral("✕"), QStringLiteral("b"), 300, 130, 12, fundoPs, QColor(110, 150, 240), 'b')
                   << circ(QStringLiteral("□"), QStringLiteral("y"), 272, 104, 12, fundoPs, QColor(240, 130, 200), 'b');
        ps1.analogicos << Analogico{QPointF(160, 160), 20, QStringLiteral("l"), QStringLiteral("l"), QStringLiteral("l3"), 'b'}
                       << Analogico{QPointF(240, 160), 20, QStringLiteral("r"), QStringLiteral("r"), QStringLiteral("r3"), 'b'};
        l << ps1;

        Console sat{QStringLiteral("Saturn"), QStringLiteral("Yabause"),
                    [](QPainter &p) {
                        preencher(p, arred(30, 55, 340, 145, 72), QColor(70, 70, 85));
                        preencher(p, elipse(63, 86, 84, 84), QColor(55, 55, 68));
                    }, {}, {}};
        sat.botoes << ret(QStringLiteral("L"), QStringLiteral("l2"), 55, 40, 90, 16, cinza, Qt::white, 'a')
                   << ret(QStringLiteral("R"), QStringLiteral("r2"), 255, 40, 90, 16, cinza, Qt::white, 'a');
        sat.botoes << cruz(105, 128, 20, 16, QColor(35, 35, 45));
        sat.botoes << ret(QStringLiteral("START"), QStringLiteral("start"), 180, 148, 40, 11, cinza, Qt::white, 'b')
                   << circ(QStringLiteral("X"), QStringLiteral("y"), 250, 100, 10, cinza, Qt::white, 'a')
                   << circ(QStringLiteral("Y"), QStringLiteral("x"), 282, 93, 10, cinza, Qt::white, 'a')
                   << circ(QStringLiteral("Z"), QStringLiteral("l"), 314, 86, 10, cinza, Qt::white, 'a')
                   << circ(QStringLiteral("A"), QStringLiteral("b"), 256, 140, 13, claro, QColor(40, 40, 50), 'b')
                   << circ(QStringLiteral("B"), QStringLiteral("a"), 288, 133, 13, claro, QColor(40, 40, 50), 'b')
                   << circ(QStringLiteral("C"), QStringLiteral("r"), 320, 126, 13, claro, QColor(40, 40, 50), 'b');
        l << sat;

        // 8BitDo M30: controle no formato do do Saturn/Mega Drive 6 botões. Os botões levam a ação do
        // RetroPad que o perfil do RetroArch (8BitDo_M30*.cfg) dá a eles: A=B, B=A, C=R, X=Y, Y=X, Z=L, L=L2, R=R2.
        Console m30{QStringLiteral("8BitDo M30 (controle)"), QString(),
                    [](QPainter &p) {
                        preencher(p, arred(30, 55, 340, 145, 72), QColor(38, 38, 44));
                        preencher(p, elipse(63, 86, 84, 84), QColor(28, 28, 33));
                    }, {}, {}};
        m30.botoes << ret(QStringLiteral("L"), QStringLiteral("l2"), 55, 40, 90, 16, cinza, Qt::white, 'a')
                   << ret(QStringLiteral("R"), QStringLiteral("r2"), 255, 40, 90, 16, cinza, Qt::white, 'a');
        m30.botoes << cruz(105, 128, 20, 16, QColor(20, 20, 24));
        m30.botoes << ret(QStringLiteral("SELECT"), QStringLiteral("select"), 150, 150, 40, 11, cinza, Qt::white, 'b')
                   << ret(QStringLiteral("START"), QStringLiteral("start"), 202, 150, 40, 11, cinza, Qt::white, 'b')
                   << circ(QStringLiteral("⌂"), QStringLiteral("menu_toggle"), 196, 118, 8, cinza, Qt::white, 'a')
                   << circ(QStringLiteral("X"), QStringLiteral("y"), 250, 100, 10, cinza, Qt::white, 'a')
                   << circ(QStringLiteral("Y"), QStringLiteral("x"), 282, 93, 10, cinza, Qt::white, 'a')
                   << circ(QStringLiteral("Z"), QStringLiteral("l"), 314, 86, 10, cinza, Qt::white, 'a')
                   << circ(QStringLiteral("A"), QStringLiteral("b"), 256, 140, 13, claro, QColor(40, 40, 50), 'b')
                   << circ(QStringLiteral("B"), QStringLiteral("a"), 288, 133, 13, claro, QColor(40, 40, 50), 'b')
                   << circ(QStringLiteral("C"), QStringLiteral("r"), 320, 126, 13, claro, QColor(40, 40, 50), 'b');
        l << m30;

        Console dc{QStringLiteral("Dreamcast"), QStringLiteral("Flycast"),
                   [](QPainter &p) {
                       QPainterPath c = arred(55, 55, 290, 110, 50);
                       c.addPath(elipse(70, 105, 90, 120));
                       c.addPath(elipse(240, 105, 90, 120));
                       preencher(p, c, QColor(232, 232, 236));
                       preencher(p, arred(170, 62, 60, 50, 4), QColor(60, 60, 75));
                   }, {}, {}};
        dc.botoes << ret(QStringLiteral("L"), QStringLiteral("l2"), 75, 38, 80, 14, cinza, Qt::white, 'a')
                  << ret(QStringLiteral("R"), QStringLiteral("r2"), 245, 38, 80, 14, cinza, Qt::white, 'a');
        dc.botoes << cruz(125, 150, 16, 14, escuro);
        dc.botoes << circ(QStringLiteral("S"), QStringLiteral("start"), 200, 150, 7, escuro, Qt::white, 'b')
                  << circ(QStringLiteral("Y"), QStringLiteral("x"), 300, 80, 13, QColor(40, 160, 70), Qt::white, 'a')
                  << circ(QStringLiteral("X"), QStringLiteral("y"), 274, 106, 13, QColor(225, 185, 20), Qt::white, 'e')
                  << circ(QStringLiteral("B"), QStringLiteral("a"), 326, 106, 13, QColor(60, 90, 220), Qt::white, 'd')
                  << circ(QStringLiteral("A"), QStringLiteral("b"), 300, 132, 13, QColor(210, 40, 40), Qt::white, 'b');
        dc.analogicos << Analogico{QPointF(112, 92), 20, QStringLiteral("l"), QStringLiteral("l"), QString(), 'e'};
        l << dc;

        Console gba{QStringLiteral("Game Boy Advance"), QStringLiteral("mGBA"),
                    [](QPainter &p) {
                        preencher(p, arred(20, 60, 360, 140, 60), QColor(95, 75, 175));
                        preencher(p, arred(125, 75, 150, 105, 6), QColor(40, 40, 52));
                    }, {}, {}};
        gba.botoes << ret(QStringLiteral("L"), QStringLiteral("l"), 35, 44, 90, 18, cinza, Qt::white, 'a')
                   << ret(QStringLiteral("R"), QStringLiteral("r"), 275, 44, 90, 18, cinza, Qt::white, 'a');
        gba.botoes << cruz(75, 118, 16, 14, QColor(45, 40, 70));
        gba.botoes << ret(QStringLiteral("START"), QStringLiteral("start"), 50, 160, 36, 9, QColor(45, 40, 70), Qt::white, 'd')
                   << ret(QStringLiteral("SELECT"), QStringLiteral("select"), 50, 178, 36, 9, QColor(45, 40, 70), Qt::white, 'd')
                   << circ(QStringLiteral("A"), QStringLiteral("a"), 332, 105, 14, claro, QColor(40, 40, 50), 'a')
                   << circ(QStringLiteral("B"), QStringLiteral("b"), 302, 135, 14, claro, QColor(40, 40, 50), 'b');
        l << gba;

        Console gb{QStringLiteral("Game Boy / Super Game Boy"), QStringLiteral("mGBA"),
                   [](QPainter &p) {
                       preencher(p, arred(125, 15, 150, 230, 14), QColor(200, 200, 190));
                       preencher(p, arred(140, 28, 120, 95, 6), QColor(70, 75, 80));
                       preencher(p, arred(155, 38, 90, 75, 2), QColor(140, 160, 110));
                   }, {}, {}};
        gb.botoes << cruz(168, 160, 13, 12, QColor(40, 40, 45));
        gb.botoes << circ(QStringLiteral("B"), QStringLiteral("b"), 228, 172, 12, QColor(150, 30, 80), Qt::white, 'b')
                  << circ(QStringLiteral("A"), QStringLiteral("a"), 254, 157, 12, QColor(150, 30, 80), Qt::white, 'd')
                  << ret(QStringLiteral("SEL"), QStringLiteral("select"), 168, 212, 24, 7, cinza, Qt::white, 'e')
                  << ret(QStringLiteral("START"), QStringLiteral("start"), 202, 212, 24, 7, cinza, Qt::white, 'd');
        l << gb;

        Console ds{QStringLiteral("Nintendo DS"), QStringLiteral("melonDS DS"),
                   [](QPainter &p) {
                       preencher(p, arred(20, 55, 360, 150, 20), QColor(210, 210, 218));
                       preencher(p, arred(140, 70, 120, 120, 4), QColor(40, 40, 52));
                   }, {}, {}};
        ds.botoes << ret(QStringLiteral("L"), QStringLiteral("l"), 35, 40, 90, 16, cinza, Qt::white, 'a')
                  << ret(QStringLiteral("R"), QStringLiteral("r"), 275, 40, 90, 16, cinza, Qt::white, 'a');
        ds.botoes << cruz(75, 120, 16, 14, escuro);
        ds.botoes << circ(QStringLiteral("X"), QStringLiteral("x"), 320, 95, 12, escuro, Qt::white, 'a')
                  << circ(QStringLiteral("A"), QStringLiteral("a"), 345, 120, 12, escuro, Qt::white, 'd')
                  << circ(QStringLiteral("B"), QStringLiteral("b"), 320, 145, 12, escuro, Qt::white, 'b')
                  << circ(QStringLiteral("Y"), QStringLiteral("y"), 295, 120, 12, escuro, Qt::white, 'e')
                  << circ(QStringLiteral("ST"), QStringLiteral("start"), 300, 178, 6, escuro, Qt::white, 'd')
                  << circ(QStringLiteral("SE"), QStringLiteral("select"), 300, 194, 6, escuro, Qt::white, 'd');
        l << ds;

        Console psp{QStringLiteral("PSP"), QStringLiteral("PPSSPP"),
                    [](QPainter &p) {
                        preencher(p, arred(20, 60, 360, 140, 65), QColor(45, 45, 55));
                        preencher(p, arred(125, 75, 150, 110, 4), QColor(15, 15, 20));
                    }, {}, {}};
        psp.botoes << ret(QStringLiteral("L"), QStringLiteral("l"), 40, 44, 90, 18, cinza, Qt::white, 'a')
                   << ret(QStringLiteral("R"), QStringLiteral("r"), 270, 44, 90, 18, cinza, Qt::white, 'a');
        psp.botoes << cruz(75, 102, 16, 14, cinza);
        psp.botoes << circ(QStringLiteral("△"), QStringLiteral("x"), 325, 85, 12, escuro, QColor(60, 200, 130), 'a')
                   << circ(QStringLiteral("○"), QStringLiteral("a"), 350, 110, 12, escuro, QColor(240, 80, 80), 'd')
                   << circ(QStringLiteral("✕"), QStringLiteral("b"), 325, 135, 12, escuro, QColor(110, 150, 240), 'b')
                   << circ(QStringLiteral("□"), QStringLiteral("y"), 300, 110, 12, escuro, QColor(240, 130, 200), 'e')
                   << ret(QStringLiteral("SEL"), QStringLiteral("select"), 236, 190, 24, 7, cinza, Qt::white, 'b')
                   << ret(QStringLiteral("START"), QStringLiteral("start"), 270, 190, 24, 7, cinza, Qt::white, 'b');
        psp.analogicos << Analogico{QPointF(78, 162), 14, QStringLiteral("l"), QStringLiteral("l"), QString(), 'b'};
        l << psp;

        Console n3ds{QStringLiteral("Nintendo 3DS"), QStringLiteral("Citra"),
                     [](QPainter &p) {
                         preencher(p, arred(20, 50, 360, 170, 20), QColor(205, 205, 215));
                         preencher(p, arred(140, 62, 120, 100, 4), QColor(40, 40, 52));
                         preencher(p, elipse(192, 180, 16, 16), QColor(170, 170, 180));   // Home
                     }, {}, {}};
        n3ds.botoes << ret(QStringLiteral("L"), QStringLiteral("l"), 30, 36, 80, 14, cinza, Qt::white, 'a')
                    << ret(QStringLiteral("ZL"), QStringLiteral("l2"), 115, 38, 36, 12, escuro, Qt::white, 'a')
                    << ret(QStringLiteral("ZR"), QStringLiteral("r2"), 249, 38, 36, 12, escuro, Qt::white, 'a')
                    << ret(QStringLiteral("R"), QStringLiteral("r"), 290, 36, 80, 14, cinza, Qt::white, 'a');
        n3ds.botoes << cruz(75, 160, 14, 12, escuro);
        n3ds.botoes << circ(QStringLiteral("X"), QStringLiteral("x"), 322, 92, 11, escuro, Qt::white, 'a')
                    << circ(QStringLiteral("A"), QStringLiteral("a"), 346, 116, 11, escuro, Qt::white, 'd')
                    << circ(QStringLiteral("B"), QStringLiteral("b"), 322, 140, 11, escuro, Qt::white, 'b')
                    << circ(QStringLiteral("Y"), QStringLiteral("y"), 298, 116, 11, escuro, Qt::white, 'e')
                    << circ(QStringLiteral("ST"), QStringLiteral("start"), 300, 182, 6, escuro, Qt::white, 'd')
                    << circ(QStringLiteral("SE"), QStringLiteral("select"), 300, 200, 6, escuro, Qt::white, 'd');
        n3ds.analogicos << Analogico{QPointF(75, 100), 17, QStringLiteral("l"), QStringLiteral("l"), QString(), 'a'}
                        << Analogico{QPointF(285, 70), 8, QStringLiteral("r"), QStringLiteral("r"), QString(), 'e'};
        l << n3ds;

        // Atari 2600: joystick CX40 no meio e as chaves do console dos lados
        Console atari{QStringLiteral("Atari 2600"), QStringLiteral("Stella"),
                      [](QPainter &p) {
                          preencher(p, arred(130, 60, 140, 140, 10), QColor(35, 35, 40));
                          preencher(p, elipse(170, 100, 60, 60), QColor(25, 25, 28));
                      }, {}, {}};
        atari.botoes << circ(QStringLiteral("F"), QStringLiteral("b"), 152, 82, 13, QColor(200, 40, 40), Qt::white, 'a');
        atari.botoes << cruz(200, 130, 20, 16, QColor(60, 60, 68));
        const QColor chave(120, 95, 60);
        const QList<std::tuple<QString, QString, double, double, char>> chaves = {
            {QStringLiteral("RESET"), QStringLiteral("start"), 20, 70, 'd'},
            {QStringLiteral("SELECT"), QStringLiteral("select"), 20, 105, 'd'},
            {QStringLiteral("COR"), QStringLiteral("l3"), 20, 140, 'd'},
            {QStringLiteral("P&B"), QStringLiteral("r3"), 20, 175, 'd'},
            {QStringLiteral("DIF.E A"), QStringLiteral("l"), 330, 70, 'e'},
            {QStringLiteral("DIF.E B"), QStringLiteral("l2"), 330, 105, 'e'},
            {QStringLiteral("DIF.D A"), QStringLiteral("r"), 330, 140, 'e'},
            {QStringLiteral("DIF.D B"), QStringLiteral("r2"), 330, 175, 'e'},
        };
        for (const auto &[rot, id, x, y, lado] : chaves)
            atari.botoes << ret(rot, id, x, y, 50, 14, chave, Qt::white, lado, Retangulo);
        l << atari;

        // Neo Geo (FinalBurn Neo): controle do AES, alavanca e A B C D em arco.
        // No FBNeo: A = B do RetroPad, B = A, C = Y, D = X; FICHA = select.
        Console neogeo{QStringLiteral("Neo Geo"), QStringLiteral("FinalBurn Neo"),
                       [](QPainter &p) {
                           preencher(p, arred(20, 55, 360, 155, 22), QColor(30, 30, 34));
                           preencher(p, elipse(55, 75, 110, 110), QColor(50, 50, 58));
                       }, {}, {}};
        neogeo.botoes << cruz(110, 130, 24, 20, QColor(70, 70, 80));
        neogeo.botoes << circ(QStringLiteral("A"), QStringLiteral("b"), 222, 160, 15, QColor(205, 40, 40), Qt::white, 'b')
                      << circ(QStringLiteral("B"), QStringLiteral("a"), 263, 145, 15, QColor(235, 200, 40), Qt::black, 'b')
                      << circ(QStringLiteral("C"), QStringLiteral("y"), 304, 133, 15, QColor(40, 160, 70), Qt::white, 'b')
                      << circ(QStringLiteral("D"), QStringLiteral("x"), 345, 124, 15, QColor(40, 90, 200), Qt::white, 'b')
                      << ret(QStringLiteral("FICHA"), QStringLiteral("select"), 215, 72, 46, 12, cinza, Qt::white, 'a')
                      << ret(QStringLiteral("START"), QStringLiteral("start"), 280, 72, 46, 12, cinza, Qt::white, 'a');
        l << neogeo;

        // Supermodel (Model 3): corridas como Daytona USA 2 e Sega Rally 2
        Console model3{QStringLiteral("Supermodel (Daytona 2, Sega Rally 2)"), QStringLiteral("Supermodel"),
                       [](QPainter &p) {
                           preencher(p, arred(15, 40, 370, 215, 16), QColor(45, 45, 60));
                           QPainterPath volante = elipse(40, 60, 120, 120);
                           volante.addEllipse(QRectF(56, 76, 88, 88));
                           p.setPen(QPen(QColor(15, 15, 20), 1.2));
                           p.setBrush(QColor(80, 80, 95));
                           volante.setFillRule(Qt::OddEvenFill);
                           p.drawPath(volante);
                       }, {}, {}};
        model3.botoes << ret(QStringLiteral("MARCHA −"), QStringLiteral("l"), 185, 55, 60, 14, cinza, Qt::white, 'a')
                      << ret(QStringLiteral("MARCHA +"), QStringLiteral("r"), 255, 55, 60, 14, cinza, Qt::white, 'a')
                      << ret(QStringLiteral("FREIO"), QStringLiteral("l2"), 228, 175, 34, 50, QColor(110, 110, 125), Qt::white,
                             'a', Retangulo)
                      << ret(QStringLiteral("ACEL."), QStringLiteral("r2"), 272, 175, 34, 50, QColor(110, 110, 125), Qt::white,
                             'a', Retangulo)
                      << circ(QStringLiteral("N"), QStringLiteral("y"), 350, 195, 9, escuro, Qt::white, 'b')
                      << ret(QStringLiteral("FREIO DE MÃO"), QStringLiteral("b"), 185, 128, 70, 14, escuro, Qt::white, 'b')
                      << ret(QStringLiteral("START"), QStringLiteral("start"), 40, 214, 46, 13, QColor(200, 40, 40), Qt::white, 'd')
                      << ret(QStringLiteral("FICHA"), QStringLiteral("select"), 130, 214, 46, 13, cinza, Qt::white, 'd');
        model3.botoes << cruz(290, 108, 13, 12, escuro);   // visões (VR) no direcional
        model3.analogicos << Analogico{QPointF(100, 120), 22, QStringLiteral("l"), QStringLiteral("l"), QString(), 'b'}
                          << Analogico{QPointF(350, 120), 18, QStringLiteral("r"), QStringLiteral("r"), QString(), 'a'};
        l << model3;
        return l;
    }();
    return lista;
}

/** Nome curto da tecla para a etiqueta. */
QString nomeCurto(const QString &t) {
    if (t.isEmpty() || t == QLatin1String("nul")) return {};
    static const QHash<QString, QString> nomes = {
        {QStringLiteral("up"), QStringLiteral("↑")}, {QStringLiteral("down"), QStringLiteral("↓")},
        {QStringLiteral("left"), QStringLiteral("←")}, {QStringLiteral("right"), QStringLiteral("→")},
        {QStringLiteral("enter"), QStringLiteral("Enter")}, {QStringLiteral("kp_enter"), QStringLiteral("Num Enter")},
        {QStringLiteral("shift"), QStringLiteral("Shift")}, {QStringLiteral("rshift"), QStringLiteral("Shift dir.")},
        {QStringLiteral("ctrl"), QStringLiteral("Ctrl")}, {QStringLiteral("rctrl"), QStringLiteral("Ctrl dir.")},
        {QStringLiteral("alt"), QStringLiteral("Alt")}, {QStringLiteral("ralt"), QStringLiteral("AltGr")},
        {QStringLiteral("space"), QStringLiteral("Espaço")}, {QStringLiteral("backspace"), QStringLiteral("Backspace")},
        {QStringLiteral("tab"), QStringLiteral("Tab")}, {QStringLiteral("escape"), QStringLiteral("Esc")},
        {QStringLiteral("pageup"), QStringLiteral("PgUp")}, {QStringLiteral("pagedown"), QStringLiteral("PgDn")},
        {QStringLiteral("insert"), QStringLiteral("Insert")}, {QStringLiteral("del"), QStringLiteral("Delete")},
        {QStringLiteral("home"), QStringLiteral("Home")}, {QStringLiteral("end"), QStringLiteral("End")},
        {QStringLiteral("backslash"), QStringLiteral("\\")}, {QStringLiteral("comma"), QStringLiteral(",")},
        {QStringLiteral("period"), QStringLiteral(".")}, {QStringLiteral("semicolon"), QStringLiteral(";")},
        {QStringLiteral("quote"), QStringLiteral("'")}, {QStringLiteral("slash"), QStringLiteral("/")},
        {QStringLiteral("minus"), QStringLiteral("-")}, {QStringLiteral("equals"), QStringLiteral("=")},
        {QStringLiteral("kp_period"), QStringLiteral("Num ,")}, {QStringLiteral("multiply"), QStringLiteral("Num *")},
        {QStringLiteral("divide"), QStringLiteral("Num /")}, {QStringLiteral("subtract"), QStringLiteral("Num -")},
        {QStringLiteral("add"), QStringLiteral("Num +")}, {QStringLiteral("kp_minus"), QStringLiteral("Num -")},
        {QStringLiteral("kp_plus"), QStringLiteral("Num +")},
    };
    if (nomes.contains(t)) return nomes[t];
    if (t.startsWith(QLatin1String("keypad"))) return QStringLiteral("Num ") + t.mid(6);
    if (t.startsWith(QLatin1String("num"))) return t.mid(3);
    if (t.size() <= 3) return t.toUpper();
    return t;
}

QString nomeControle(const QString &btn, const QString &eixo) {
    if (!btn.isEmpty()) {
        if (btn.startsWith(QLatin1Char('h'))) {
            static const QHash<QString, QString> dir = {{QStringLiteral("up"), QStringLiteral("↑")},
                                                         {QStringLiteral("down"), QStringLiteral("↓")},
                                                         {QStringLiteral("left"), QStringLiteral("←")},
                                                         {QStringLiteral("right"), QStringLiteral("→")}};
            return QObject::tr("Dir. %1").arg(dir.value(btn.mid(2), btn));
        }
        return QObject::tr("Bot. %1").arg(btn);
    }
    if (!eixo.isEmpty()) return QObject::tr("Eixo %1").arg(eixo);
    return {};
}

bool vazio(const QString &v) { return v.isEmpty() || v == QLatin1String("nul"); }

const QStringList IDS = {
    QStringLiteral("b"), QStringLiteral("a"), QStringLiteral("y"), QStringLiteral("x"), QStringLiteral("select"),
    QStringLiteral("start"), QStringLiteral("up"), QStringLiteral("down"), QStringLiteral("left"), QStringLiteral("right"),
    QStringLiteral("l"), QStringLiteral("r"), QStringLiteral("l2"), QStringLiteral("r2"), QStringLiteral("l3"),
    QStringLiteral("r3"), QStringLiteral("l_x_minus"), QStringLiteral("l_x_plus"), QStringLiteral("l_y_minus"),
    QStringLiteral("l_y_plus"), QStringLiteral("r_x_minus"), QStringLiteral("r_x_plus"), QStringLiteral("r_y_minus"),
    QStringLiteral("r_y_plus"),
};

} // namespace

// ---------------------------------------------------------------- desenho

DesenhoControle::DesenhoControle(QWidget *pai) : QWidget(pai) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setMinimumSize(480, 312);
}

void DesenhoControle::definir(int console, int jogador) {
    m_console = qBound(0, console, int(consoles().size()) - 1);
    m_jogador = jogador;
    recarregar();
}

void DesenhoControle::recarregar() {
    const QString prefixo = QStringLiteral("input_player%1_").arg(m_jogador);
    m_teclas.clear();
    m_btn.clear();
    m_eixo.clear();
    // Qual dos controles ligados é deste jogador (mesma ordem que o RetroArch encontra).
    bool ok = false;
    const int indice = Ra::valor(prefixo + QStringLiteral("joypad_index")).toInt(&ok);
    m_indiceControle = ok ? indice : m_jogador - 1;
    QHash<QString, QString> perfil;
    if (m_leitor) {
        const auto lista = m_leitor->dispositivos();
        if (m_indiceControle >= 0 && m_indiceControle < lista.size()) {
            const auto &c = lista[m_indiceControle];
            perfil = Ra::bindsDoControle(c.nome, c.vendor, c.produto);
        }
    }
    for (const QString &id : IDS) {
        m_teclas[id] = Ra::valor(prefixo + id);
        QString btn = Ra::valor(prefixo + id + QStringLiteral("_btn"));
        QString eixo = Ra::valor(prefixo + id + QStringLiteral("_axis"));
        if (vazio(btn)) btn = perfil.value(QStringLiteral("input_") + id + QStringLiteral("_btn"));
        if (vazio(eixo)) eixo = perfil.value(QStringLiteral("input_") + id + QStringLiteral("_axis"));
        if (!vazio(btn)) m_btn[id] = btn;
        if (!vazio(eixo)) m_eixo[id] = eixo;
    }
    // Home do controle abre o menu do RetroArch: é um atalho geral, não do jogador.
    m_teclas[QStringLiteral("menu_toggle")] = Ra::valor(QStringLiteral("input_menu_toggle"));
    {
        QString btn = Ra::valor(QStringLiteral("input_menu_toggle_btn"));
        if (vazio(btn)) btn = perfil.value(QStringLiteral("input_menu_toggle_btn"));
        if (!vazio(btn)) m_btn[QStringLiteral("menu_toggle")] = btn;
    }
    // Analógicos sem eixo próprio: o perfil do RetroArch diz só o "+" (l_x_plus), o "-" é o mesmo eixo.
    for (const QString &s : {QStringLiteral("l_x"), QStringLiteral("l_y"), QStringLiteral("r_x"), QStringLiteral("r_y")}) {
        const QString mais = s + QStringLiteral("_plus"), menos = s + QStringLiteral("_minus");
        if (m_eixo.contains(mais) && !m_eixo.contains(menos)) {
            QString e = m_eixo[mais];
            e[0] = e[0] == QLatin1Char('+') ? QLatin1Char('-') : QLatin1Char('+');
            m_eixo[menos] = e;
        } else if (m_eixo.contains(menos) && !m_eixo.contains(mais)) {
            QString e = m_eixo[menos];
            e[0] = e[0] == QLatin1Char('+') ? QLatin1Char('-') : QLatin1Char('+');
            m_eixo[mais] = e;
        }
    }
    m_teclado.clear();
    update();
}

bool DesenhoControle::apertado(const QString &id) const {
    if (id.isEmpty()) return false;
    if (m_teclado.contains(id)) return true;
    if (m_btn.contains(id) && m_botoes.value(m_btn[id])) return true;
    if (m_eixo.contains(id)) {
        const QString &e = m_eixo[id];
        const double v = m_eixos.value(e.mid(1), e[0] == QLatin1Char('+') ? -1.0 : 1.0);
        return (e[0] == QLatin1Char('+') ? v : -v) > 0.5;
    }
    return false;
}

double DesenhoControle::eixo(const QString &mais, const QString &menos) const {
    const double teclado = (m_teclado.contains(mais) ? 1.0 : 0.0) - (m_teclado.contains(menos) ? 1.0 : 0.0);
    if (teclado != 0.0) return teclado;
    if (m_eixo.contains(mais)) {
        const QString &e = m_eixo[mais];
        const double v = m_eixos.value(e.mid(1), 0.0);
        return e[0] == QLatin1Char('+') ? v : -v;
    }
    return 0.0;
}

QString DesenhoControle::rotulo(const QString &id) const {
    QStringList partes;
    const QString t = nomeCurto(m_teclas.value(id));
    if (!t.isEmpty()) partes << t;
    if (m_leitor && m_leitor->quantos()) {
        const QString c = nomeControle(m_btn.value(id), m_eixo.value(id));
        if (!c.isEmpty()) partes << c;
    }
    return partes.join(QLatin1Char('\n'));
}

namespace {
void etiqueta(QPainter &p, const QRectF &alvo, char lado, const QString &texto) {
    if (texto.isEmpty()) return;
    QFont f = p.font();
    f.setPointSizeF(6.5);
    p.setFont(f);
    const QFontMetricsF fm(f);
    const QStringList linhas = texto.split(QLatin1Char('\n'));
    double l = 0;
    for (const QString &s : linhas) l = qMax(l, fm.horizontalAdvance(s));
    const double a = fm.height() * linhas.size();
    QRectF r(0, 0, l + 4, a + 1);
    const QPointF c = alvo.center();
    switch (lado) {
    case 'a': r.moveCenter(QPointF(c.x(), alvo.top() - r.height() / 2 - 2)); break;
    case 'e': r.moveCenter(QPointF(alvo.left() - r.width() / 2 - 2, c.y())); break;
    case 'd': r.moveCenter(QPointF(alvo.right() + r.width() / 2 + 2, c.y())); break;
    default: r.moveCenter(QPointF(c.x(), alvo.bottom() + r.height() / 2 + 2)); break;
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 240, 230));
    p.drawRoundedRect(r, 2, 2);
    p.setPen(QColor(20, 20, 30));
    p.drawText(r, Qt::AlignCenter, texto);
}
} // namespace

void DesenhoControle::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(16, 24, 56));
    const double esc = qMin(width() / LARG, height() / ALT);
    p.translate((width() - LARG * esc) / 2, (height() - ALT * esc) / 2);
    p.scale(esc, esc);
    const Console &c = consoles()[m_console];

    // botões de cima primeiro (ficam atrás do corpo), depois o corpo e o resto
    auto desenharBotao = [&](const Botao &b) {
        const bool ap = apertado(b.id);
        p.setPen(QPen(b.cor.darker(170), 0.8));
        p.setBrush(ap ? VERDE : b.cor);
        if (b.forma == Circulo) p.drawEllipse(b.r);
        else if (b.forma == Pilula) p.drawRoundedRect(b.r, b.r.height() / 2, b.r.height() / 2);
        else p.drawRect(b.r);
        if (!b.rotulo.isEmpty()) {
            QFont f = p.font();
            f.setBold(true);
            f.setPointSizeF(qMin(b.r.height() * 0.55, 9.0));
            p.setFont(f);
            p.setPen(ap ? QColor(20, 20, 20) : b.corTexto);
            p.drawText(b.r, Qt::AlignCenter, b.rotulo);
        }
    };
    QRectF corpo(0, 50, LARG, ALT);   // o que está acima de y=50 é gatilho/ombro
    for (const Botao &b : c.botoes)
        if (b.r.bottom() < corpo.top() + 12) desenharBotao(b);
    c.corpo(p);
    for (const Botao &b : c.botoes)
        if (b.r.bottom() >= corpo.top() + 12) desenharBotao(b);
    for (const Analogico &a : c.analogicos) {
        const bool clique = apertado(a.clique);
        p.setPen(Qt::NoPen);
        p.setBrush(clique ? VERDE : QColor(35, 35, 42));
        p.drawEllipse(a.c, a.raio, a.raio);
        const double x = eixo(a.x + QStringLiteral("_x_plus"), a.x + QStringLiteral("_x_minus"));
        const double y = eixo(a.y + QStringLiteral("_y_plus"), a.y + QStringLiteral("_y_minus"));
        const QPointF capa = a.c + QPointF(x, y) * a.raio * 0.45;
        const bool mexeu = std::abs(x) > 0.3 || std::abs(y) > 0.3;
        p.setBrush(mexeu ? VERDE : QColor(150, 150, 160));
        p.setPen(QPen(QColor(60, 60, 70), 0.8));
        p.drawEllipse(capa, a.raio * 0.55, a.raio * 0.55);
    }
    // etiquetas por cima de tudo
    for (const Botao &b : c.botoes)
        if (!b.id.isEmpty()) etiqueta(p, b.r, b.lado, rotulo(b.id));
    for (const Analogico &a : c.analogicos) {
        const QString pre = a.x;
        QStringList partes;
        const QString cima = nomeCurto(m_teclas.value(pre + QStringLiteral("_y_minus")));
        const QString baixo = nomeCurto(m_teclas.value(pre + QStringLiteral("_y_plus")));
        const QString esq = nomeCurto(m_teclas.value(pre + QStringLiteral("_x_minus")));
        const QString dir = nomeCurto(m_teclas.value(pre + QStringLiteral("_x_plus")));
        if (!(cima + baixo + esq + dir).isEmpty())
            partes << QStringLiteral("%1 %2 %3 %4").arg(cima.isEmpty() ? QStringLiteral("—") : cima,
                                                         esq.isEmpty() ? QStringLiteral("—") : esq,
                                                         baixo.isEmpty() ? QStringLiteral("—") : baixo,
                                                         dir.isEmpty() ? QStringLiteral("—") : dir);
        if (!a.clique.isEmpty() && !nomeCurto(m_teclas.value(a.clique)).isEmpty())
            partes << tr("clique: %1").arg(nomeCurto(m_teclas.value(a.clique)));
        if (m_leitor && m_leitor->quantos() && m_eixo.contains(pre + QStringLiteral("_x_plus")))
            partes << tr("Eixos %1/%2").arg(m_eixo.value(pre + QStringLiteral("_x_plus")).mid(1),
                                             m_eixo.value(pre + QStringLiteral("_y_plus")).mid(1));
        etiqueta(p, QRectF(a.c.x() - a.raio, a.c.y() - a.raio, 2 * a.raio, 2 * a.raio), a.lado, partes.join(QLatin1Char('\n')));
    }
    p.resetTransform();
    p.setPen(QColor(200, 200, 215));
    QFont f = font();
    p.setFont(f);
    p.drawText(rect().adjusted(8, 4, -8, -4), Qt::AlignTop | Qt::AlignLeft,
               c.nucleo.isEmpty() ? tr("%1 — jogador %2 — cada botão mostra o que ele faz no RetroArch").arg(c.nome).arg(m_jogador)
                                  : tr("%1 — núcleo %2 — jogador %3").arg(c.nome, c.nucleo).arg(m_jogador));
    if (!hasFocus())
        p.drawText(rect().adjusted(8, 4, -8, -6), Qt::AlignBottom | Qt::AlignHCenter,
                   tr("Clique aqui para testar o teclado; clique num botão para trocar a tecla ou o botão do controle."));
}

bool DesenhoControle::event(QEvent *e) {
    // Com o desenho selecionado, as teclas são do teste: os atalhos dos botões do menu (ex.: "Pausa (P)")
    // não podem pegá-las antes. Só Esc e Tab continuam com o menu.
    if (e->type() == QEvent::ShortcutOverride) {
        const int k = static_cast<QKeyEvent *>(e)->key();
        if (k != Qt::Key_Escape && k != Qt::Key_Tab && k != Qt::Key_Backtab) {
            e->accept();
            return true;
        }
    }
    return QWidget::event(e);
}

void DesenhoControle::keyPressEvent(QKeyEvent *e) {
    if (e->isAutoRepeat()) return;
    const QString nome = nomeTeclaRetroArch(int(e->nativeScanCode()) - 8);
    bool achou = false;
    for (auto it = m_teclas.cbegin(); it != m_teclas.cend(); ++it)
        if (!nome.isEmpty() && it.value() == nome) {
            m_teclado.insert(it.key());
            achou = true;
        }
    if (achou) update();
    else QWidget::keyPressEvent(e);
}

void DesenhoControle::keyReleaseEvent(QKeyEvent *e) {
    if (e->isAutoRepeat()) return;
    const QString nome = nomeTeclaRetroArch(int(e->nativeScanCode()) - 8);
    for (auto it = m_teclas.cbegin(); it != m_teclas.cend(); ++it)
        if (it.value() == nome) m_teclado.remove(it.key());
    update();
}

namespace {
QString nomeDaAcao(const QString &id) {
    static const QHash<QString, QString> nomes = {
        {QStringLiteral("up"), QObject::tr("Cima")}, {QStringLiteral("down"), QObject::tr("Baixo")},
        {QStringLiteral("left"), QObject::tr("Esquerda")}, {QStringLiteral("right"), QObject::tr("Direita")},
        {QStringLiteral("menu_toggle"), QObject::tr("Menu do RetroArch")},
        {QStringLiteral("l3"), QObject::tr("Apertar o analógico esquerdo")},
        {QStringLiteral("r3"), QObject::tr("Apertar o analógico direito")},
    };
    return nomes.value(id);
}
} // namespace

QPointF DesenhoControle::paraDesenho(const QPointF &p) const {
    const double esc = qMin(width() / LARG, height() / ALT);
    return (p - QPointF((width() - LARG * esc) / 2, (height() - ALT * esc) / 2)) / esc;
}

QString DesenhoControle::idEm(const QPointF &q, bool *analogico) const {
    const Console &c = consoles()[m_console];
    if (analogico) *analogico = false;
    for (const Botao &b : c.botoes)
        if (!b.id.isEmpty() && b.r.adjusted(-2, -2, 2, 2).contains(q)) return b.id;
    for (const Analogico &a : c.analogicos)
        if (std::hypot(q.x() - a.c.x(), q.y() - a.c.y()) <= a.raio + 2) {
            if (analogico) *analogico = true;
            return a.x;
        }
    return {};
}

void DesenhoControle::mouseMoveEvent(QMouseEvent *e) {
    setCursor(idEm(paraDesenho(e->position())).isEmpty() ? Qt::ArrowCursor : Qt::PointingHandCursor);
}

void DesenhoControle::mousePressEvent(QMouseEvent *e) {
    setFocus();
    update();
    if (e->button() != Qt::LeftButton) return;
    const QPointF q = paraDesenho(e->position());
    const Console &c = consoles()[m_console];
    bool analogico = false;
    const QString id = idEm(q, &analogico);
    if (id.isEmpty()) return;
    const QPoint onde = e->globalPosition().toPoint();
    if (!analogico) {
        QString nome;
        for (const Botao &b : c.botoes)
            if (b.id == id) nome = b.rotulo;
        const QString acao = nomeDaAcao(id);
        menuDoBotao(id, acao.isEmpty() ? QStringLiteral("%1: %2").arg(c.nome, nome) : QStringLiteral("%1: %2").arg(c.nome, acao), onde);
        return;
    }
    // analógico: uma entrada por direção (e o clique, se houver)
    QMenu menu(this);
    const QString lado = id == QLatin1String("l") ? tr("esquerdo") : tr("direito");
    const QList<QPair<QString, QString>> dirs = {
        {id + QStringLiteral("_y_minus"), tr("↑ para cima")}, {id + QStringLiteral("_y_plus"), tr("↓ para baixo")},
        {id + QStringLiteral("_x_minus"), tr("← para a esquerda")}, {id + QStringLiteral("_x_plus"), tr("→ para a direita")},
    };
    for (const auto &d : dirs) {
        const QString nome = tr("%1: analógico %2 %3").arg(c.nome, lado, d.second);
        QMenu *sub = menu.addMenu(tr("Analógico %1 %2").arg(lado, d.second));
        sub->addAction(tr("Escolher o botão ou eixo do controle…"), this, [=] { trocar(d.first, nome, 0); });
        sub->addAction(tr("Escolher a tecla…"), this, [=] { trocar(d.first, nome, 1); });
        sub->addAction(tr("Voltar ao automático (perfil do controle)"), this, [=] { trocar(d.first, nome, 2); });
    }
    for (const Analogico &a : c.analogicos)
        if (a.x == id && !a.clique.isEmpty()) {
            menu.addSeparator();
            const QString clique = a.clique;
            const QString nome = tr("%1: %2").arg(c.nome, nomeDaAcao(clique));
            QMenu *sub = menu.addMenu(nomeDaAcao(clique));
            sub->addAction(tr("Escolher o botão do controle…"), this, [=] { trocar(clique, nome, 0); });
            sub->addAction(tr("Escolher a tecla…"), this, [=] { trocar(clique, nome, 1); });
            sub->addAction(tr("Voltar ao automático (perfil do controle)"), this, [=] { trocar(clique, nome, 2); });
        }
    menu.exec(onde);
}

void DesenhoControle::menuDoBotao(const QString &id, const QString &nome, const QPoint &onde) {
    QMenu menu(this);
    menu.addSection(nome);
    menu.addAction(QIcon::fromTheme(QStringLiteral("input-gaming")), tr("Escolher o botão do controle…"), this,
                   [=] { trocar(id, nome, 0); });
    menu.addAction(QIcon::fromTheme(QStringLiteral("input-keyboard")), tr("Escolher a tecla…"), this, [=] { trocar(id, nome, 1); });
    menu.addSeparator();
    menu.addAction(tr("Voltar ao automático (perfil do controle)"), this, [=] { trocar(id, nome, 2); });
    menu.exec(onde);
}

void DesenhoControle::trocar(const QString &id, const QString &nome, int como) {
    // O Home/menu é um atalho geral; o resto é do jogador escolhido.
    const QString chave = id == QLatin1String("menu_toggle") ? QStringLiteral("input_menu_toggle")
                                                             : QStringLiteral("input_player%1_").arg(m_jogador) + id;
    const QString nul = QStringLiteral("nul");
    QHash<QString, QString> v;
    if (como == 2) {
        v[chave + QStringLiteral("_btn")] = nul;
        v[chave + QStringLiteral("_axis")] = nul;
    } else {
        DialogoCaptura d(como == 0, nome, this);
        if (d.exec() != QDialog::Accepted) return;
        const bool limpar = d.tipo() == QLatin1String("limpar");
        if (como == 1) {
            if (d.tipo() == QLatin1String("key")) {
                QStringList outros = Ra::usosDaTecla(d.valor());
                outros.removeAll(chave);
                if (!outros.isEmpty()
                    && QMessageBox::question(this, tr("Tecla em uso"),
                                             tr("A tecla “%1” já é usada em:\n%2\n\nUsar também aqui? As duas ações vão "
                                                "acontecer juntas quando você apertar.")
                                                 .arg(d.valor(), outros.join(QLatin1Char('\n'))))
                           != QMessageBox::Yes)
                    return;
            }
            v[chave] = limpar ? nul : d.valor();
        } else {
            if (!limpar && !d.botao().isEmpty()) {
                QStringList outros = Ra::usosDoBotao(d.botao(), chave);
                for (QString &o : outros) o = QStringLiteral("• ") + o.mid(6);   // sem "input_"
                if (!outros.isEmpty()
                    && QMessageBox::question(this, tr("Botão em uso"),
                                             tr("Esse botão do controle já é usado em:\n%1\n\nUsar também aqui? As duas "
                                                "ações vão acontecer juntas quando você apertar.")
                                                 .arg(outros.join(QLatin1Char('\n'))))
                           != QMessageBox::Yes)
                    return;
            }
            v[chave + QStringLiteral("_btn")] = limpar || d.botao().isEmpty() ? nul : d.botao();
            v[chave + QStringLiteral("_axis")] = limpar || d.eixo().isEmpty() ? nul : d.eixo();
        }
    }
    Ra::definir(v);
    recarregar();
    emit mudou();
}

void DesenhoControle::focusOutEvent(QFocusEvent *e) {
    m_teclado.clear();
    update();
    QWidget::focusOutEvent(e);
}

void DesenhoControle::showEvent(QShowEvent *e) {
    QWidget::showEvent(e);
    if (!m_leitor) {   // os controles só ficam abertos enquanto a aba aparece
        m_leitor = new LeitorControles(this);
        connect(m_leitor, &LeitorControles::estado, this, [this](int indice, const QString &tipo, const QString &valor, double v) {
            if (indice != m_indiceControle) return;
            if (tipo == QLatin1String("btn")) m_botoes[valor] = v > 0.5;
            else m_eixos[valor] = v;
            update();
        });
    }
    m_botoes.clear();
    m_eixos.clear();
    recarregar();
    setFocus();
}

void DesenhoControle::hideEvent(QHideEvent *e) {
    delete m_leitor;
    m_leitor = nullptr;
    QWidget::hideEvent(e);
}

// ---------------------------------------------------------------- aba

PaginaEsquemas::PaginaEsquemas(QWidget *pai) : QWidget(pai) {
    auto *lay = new QVBoxLayout(this);
    auto *topo = new QHBoxLayout;
    m_console = new QComboBox;
    for (const Console &c : consoles()) m_console->addItem(c.nome);
    m_jogador = new QComboBox;
    m_jogador->addItems({tr("Jogador 1"), tr("Jogador 2")});
    topo->addWidget(new QLabel(tr("Console:")));
    topo->addWidget(m_console);
    topo->addWidget(m_jogador);
    topo->addStretch(1);
    lay->addLayout(topo);
    m_desenho = new DesenhoControle;
    lay->addWidget(m_desenho, 1);
    connect(m_desenho, &DesenhoControle::mudou, this, &PaginaEsquemas::mudou);
    auto *nota = new QLabel(tr("Cada botão mostra a tecla (e o botão do controle, se houver um ligado) que o aciona, "
                               "pelas configurações atuais e pelo mapeamento do núcleo de cada console. Clique num botão para trocar a tecla ou o botão do controle. "
                               "Aperte para ver o botão acender: as teclas valem com o desenho selecionado (clique nele)."));
    nota->setWordWrap(true);
    lay->addWidget(nota);
    const auto trocar = [this] { m_desenho->definir(m_console->currentIndex(), m_jogador->currentIndex() + 1); };
    connect(m_console, &QComboBox::currentIndexChanged, this, trocar);
    connect(m_jogador, &QComboBox::currentIndexChanged, this, trocar);
    trocar();
}

void PaginaEsquemas::recarregar() {
    m_desenho->recarregar();
}
