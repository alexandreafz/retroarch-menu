#pragma once

#include <QHash>
#include <QSet>
#include <QWidget>

class LeitorControles;
class QComboBox;

/**
 * Desenho do controle de um console com a tecla (e o botão do controle) que aciona cada botão,
 * conforme a configuração atual do RetroArch e o mapeamento do núcleo daquele console.
 * O botão acende quando a tecla ou o botão do controle é apertado.
 */
class DesenhoControle : public QWidget {
    Q_OBJECT
public:
    explicit DesenhoControle(QWidget *pai = nullptr);
    void definir(int console, int jogador);
    /** Relê as teclas e os botões (depois de mudar a configuração). */
    void recarregar();
    QSize sizeHint() const override { return {720, 450}; }

signals:
    /** Uma tecla ou botão do controle foi trocado clicando no desenho. */
    void mudou();

protected:
    bool event(QEvent *e) override;
    void paintEvent(QPaintEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void keyReleaseEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void hideEvent(QHideEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;

private:
    bool apertado(const QString &id) const;
    double eixo(const QString &mais, const QString &menos) const;
    QString rotulo(const QString &id) const;
    /** Ponto do widget -> coordenadas do desenho (400x260). */
    QPointF paraDesenho(const QPointF &p) const;
    /** Id do botão (ou do analógico, "l"/"r") sob o ponto do desenho; vazio se nenhum. */
    QString idEm(const QPointF &q, bool *analogico = nullptr) const;
    /** Menu do botão clicado: trocar o botão do controle, a tecla ou voltar ao automático. */
    void menuDoBotao(const QString &id, const QString &nome, const QPoint &onde);
    void trocar(const QString &id, const QString &nome, int como);   // 0 controle, 1 tecla, 2 automático

    int m_console = 0, m_jogador = 1;
    QHash<QString, QString> m_teclas, m_btn, m_eixo;   // id do RetroPad -> tecla / botão / eixo
    QSet<QString> m_teclado;                          // ids apertados no teclado
    QHash<QString, bool> m_botoes;                    // botão do controle ("3", "h0up") -> apertado
    QHash<QString, double> m_eixos;                   // eixo do controle ("2") -> posição
    LeitorControles *m_leitor = nullptr;
    int m_indiceControle = -1;
};

/** Aba "Esquemas dos consoles" da página Controles. */
class PaginaEsquemas : public QWidget {
    Q_OBJECT
public:
    explicit PaginaEsquemas(QWidget *pai = nullptr);
    void recarregar();

signals:
    void mudou();

private:
    QComboBox *m_console;
    QComboBox *m_jogador;
    DesenhoControle *m_desenho;
};
