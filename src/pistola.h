#pragma once

#include <QDialog>
#include <QWidget>

class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;
class QTableWidget;

/** Espera um botão do mouse (ou a roda) para uma ação da pistola. */
class DialogoMouse : public QDialog {
    Q_OBJECT
public:
    DialogoMouse(const QString &acao, QWidget *pai = nullptr);
    /** Botão no formato do RetroArch ("1" esquerdo, "2" direito, "3" meio, "4", "5", "wu", "wd"…) ou "" = limpar. */
    QString botao() const { return m_botao; }

protected:
    void mousePressEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;

private:
    QString m_botao;
};

/**
 * Aba "Pistola (Saturn)" da página Controles: liga a Virtua Gun (ou a Stunner) do Beetle Saturn
 * jogo a jogo e configura os botões da pistola do jogador 1 (mouse, teclado e controle) e a mira.
 */
class PaginaPistola : public QWidget {
    Q_OBJECT
public:
    explicit PaginaPistola(QWidget *pai = nullptr);
    void recarregar();

protected:
    void showEvent(QShowEvent *e) override;

private:
    void ativar(const QString &caminhoJogo, const QString &nomeJogo, const QString &coreAtual);
    void ativarNoJogoAberto();
    void ativarEmOutroJogo();
    void trocarTipo();
    void desativar();
    void editar(int linha, int coluna);

    QListWidget *m_jogos;
    QComboBox *m_tipo;
    QPushButton *m_trocar, *m_desativar;
    QTableWidget *m_botoes;
    QComboBox *m_mira, *m_corMira;
};
