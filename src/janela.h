#pragma once

#include "retroarch.h"

#include <QMainWindow>

class PaginaControles;
class PaginaNetplay;
class PaginaNucleos;
class QComboBox;
class QFileSystemModel;
class QKeySequenceEdit;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QShortcut;
class QStackedWidget;
class QTabWidget;
class QTreeView;
class QTreeWidget;

class Janela : public QMainWindow {
    Q_OBJECT
public:
    explicit Janela(QWidget *pai = nullptr);
    /** Salva uma imagem de cada página em pasta/NN.png (para testes: RETROARCH_MENU_CAPTURA). */
    void capturar(const QString &pasta);

private:
    QWidget *criarPaginaJogo();
    QWidget *criarPaginaCarregar();
    QWidget *criarPaginaSaves();
    QWidget *criarPaginaFiltros();
    QWidget *criarPaginaOpcoes();

    void atualizarStatus();
    void atualizarSlots();
    void preencherRecentes();
    /** Pasta de jogos atual (rgui_browser_directory) e mostra ela na aba "Pasta de jogos". */
    QString pastaDeJogos() const;
    void mostrarPastaDeJogos();
    void preencherShaders();
    /** Mostra qual shader está em uso (rótulo e negrito na lista), sem refazer a lista. */
    void marcarShaderAtual();
    void preencherFiltros();
    void marcarFiltroAtual();
    void atualizarBotoesFavorito();
    void escolherCores(const QString &jogo, const QString &corePreferido = {});

    /** Jogo aberto agora (ou o último do histórico): caminho e core. */
    bool jogoAtual(QString &jogo, Core &core) const;
    void jogar(const QString &jogo, const QString &core, int slotParaCarregar = -2, const QStringList &extras = {});
    void reabrirJogo();
    void comandoNoJogo(const QString &cmd, const QString &aviso);
    /** O botão mostra a tecla do RetroArch (chave do retroarch.cfg) e a tecla aciona o botão. */
    void registrarTecla(QPushButton *b, const QString &texto, const QString &chave);
    void atualizarTeclas();
    /** Texto do botão com a tecla do RetroArch, como atualizarTeclas() mostra. */
    QString textoComTecla(const QString &texto, const QString &chave) const;
    /**
     * Gravação de vídeo: o RetroArch não diz se está gravando, então o estado vem da pasta de vídeos
     * (um arquivo novo que cresce = gravando). Chamado a cada segundo.
     */
    void acompanharGravacao();
    void clicarGravar();
    void mostrarGravacao();
    QString pastaGravacoes() const;

    struct BotaoComTecla {
        QPushButton *botao;
        QString texto, chave;
    };
    QList<BotaoComTecla> m_botoesComTecla;
    QList<QShortcut *> m_teclas;

    Status m_status;
    QListWidget *m_menu;
    QStackedWidget *m_paginas;
    QLabel *m_barra;

    // Jogo
    QLabel *m_titulo, *m_detalhe;
    QList<QPushButton *> m_soComJogo;
    QPushButton *m_voltar, *m_abrirRa, *m_sairRa;
    QPushButton *m_gravar = nullptr;
    enum class Gravacao { Parada, Iniciando, Gravando } m_gravacao = Gravacao::Parada;
    qint64 m_gravacaoInicio = 0;          // ms desde a época
    QString m_gravacaoArquivo, m_gravacaoUltima;
    QStringList m_gravacoesAntes;         // arquivos que já existiam ao pedir para gravar

    // Carregar
    QTabWidget *m_abasCarregar;
    QListWidget *m_recentes;
    QTreeView *m_arvore;
    QFileSystemModel *m_arquivos;
    QLabel *m_rotuloPasta;
    QComboBox *m_cores;
    QString m_jogoEscolhido;

    // Saves
    QLabel *m_savesJogo;
    QListWidget *m_slots;
    QPushButton *m_salvar, *m_carregar, *m_apagar;

    // Filtros
    QLabel *m_shaderAtual, *m_filtroAtual;
    QLineEdit *m_buscaShader;
    QTreeWidget *m_shaders;
    QListWidget *m_filtros;
    QPushButton *m_favShader, *m_favFiltro;

    PaginaControles *m_controles;
    PaginaNucleos *m_nucleos;
    PaginaNetplay *m_netplay = nullptr;
    void atualizarFiltrosDeJogos();

    // Opções
    QKeySequenceEdit *m_atalho;
};
