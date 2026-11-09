#pragma once

#include <QDialog>
#include <QList>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QTableWidget;

/**
 * Lê os controles (joysticks) direto do evdev e traduz botões, eixos e direcionais
 * para a numeração que o driver "udev" do RetroArch usa nos _btn / _axis.
 */
class LeitorControles : public QObject {
    Q_OBJECT
public:
    explicit LeitorControles(QObject *pai = nullptr);
    ~LeitorControles() override;
    int quantos() const { return m_disps.size(); }
    QStringList nomes() const;
    struct Info {
        QString nome;
        int vendor = 0, produto = 0;
    };
    QList<Info> dispositivos() const;

signals:
    /** tipo = "btn" (botão ou direcional "h0up") ou "axis" ("+2", "-0"). */
    void capturado(const QString &tipo, const QString &valor, const QString &dispositivo);
    /**
     * Cada mudança, para quem quer o estado (aba Esquemas): indice = posição em dispositivos();
     * "btn" com valor 1/0 (direcionais como "h0up"…), "axis" com o eixo ("2") e a posição de -1 a 1.
     */
    void estado(int indice, const QString &tipo, const QString &valor, double v);

private:
    struct Disp;
    void ler(Disp *d);
    QList<Disp *> m_disps;
};

/** Espera uma tecla ou um botão do controle para uma ação. */
class DialogoCaptura : public QDialog {
    Q_OBJECT
public:
    DialogoCaptura(bool controle, const QString &acao, QWidget *pai = nullptr);
    QString tipo() const { return m_tipo; }     // "key", "controle" ou "limpar"
    QString valor() const { return m_valor; }   // a tecla
    QString botao() const { return m_botao; }   // controle: botão ("8", "h0up") ou ""
    QString eixo() const { return m_eixo; }     // controle: eixo ("+4") ou ""

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    bool m_controle;
    QLabel *m_aviso;
    QString m_tipo, m_valor, m_botao, m_eixo;
};

/** Página "Controles": jogadores 1 e 2 e atalhos, teclado e controle; salva o perfil do controle e perfis do teclado. */
class PaginaControles : public QWidget {
    Q_OBJECT
public:
    explicit PaginaControles(QWidget *pai = nullptr);
    void recarregar();

signals:
    /** Teclas mudaram (edição ou perfil restaurado): os atalhos dos botões do menu têm de acompanhar. */
    void teclasMudaram();

private:
    void editar(int linha, int coluna);
    /** Janelas de perfis salvos (salvar, substituir, restaurar, renomear, excluir). */
    void perfisDoControle();
    void perfisDoTeclado();
    /** Grava a coluna Controle do jogador no perfil ativo do controle ligado e guarda uma cópia com o nome. */
    bool salvarControle(const QString &nome, QString *erro);
    /** Restaura a cópia e aplica os botões dela no jogador (os botões da tabela valem mais que o perfil). */
    bool aplicarControle(const QString &nome, QString *erro);
    /** 1 ou 2 para os jogadores; 0 para os atalhos. */
    int jogador() const;
    QString prefixo() const;   // "input_player2_" ou "input_"

    QComboBox *m_grupo;
    QComboBox *m_qualControle;
    QLabel *m_rotuloControle;
    QCheckBox *m_seisBotoes;
    QTableWidget *m_tabela;
};

/** Nome da ação para mostrar ao usuário ("input_exit_emulator" -> "Sair do RetroArch"). */
QString rotuloDaAcao(const QString &chave);
/** Botão e eixo do controle como texto ("Botão 3", "Direcional ↑", "Eixo +2"), ou "". */
QString textoDoControle(const QString &btn, const QString &eixo);

/** Nome que o RetroArch usa para a tecla (código evdev), ou "" se não houver. */
QString nomeTeclaRetroArch(int codigoEvdev);
