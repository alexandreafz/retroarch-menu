#pragma once

#include <QHash>
#include <QList>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QNetworkAccessManager;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QUdpSocket;

/** Escolha de jogo (recentes ou um arquivo) e do núcleo que serve para ele. */
class EscolhaJogo : public QWidget {
    Q_OBJECT
public:
    explicit EscolhaJogo(QWidget *pai = nullptr);
    QString jogo() const;
    QString core() const;
    /** Põe este jogo (e, se der, o núcleo com esse nome) na escolha. */
    void escolher(const QString &jogo, const QString &nomeNucleo = {});
    void recarregar();

signals:
    /** O item “Apagar os jogos recentes…” do fim da lista apagou o histórico do RetroArch. */
    void recentesApagados();

private:
    void preencherCores(const QString &preferido = {});
    void apagarRecentes();
    QComboBox *m_jogos;
    QComboBox *m_cores;
    int m_ultimo = 0;   // último jogo escolhido (para voltar a ele quando o item de apagar é clicado)
};

/**
 * Página "Netplay": jogar pela internet ou pela rede local.
 * Ajustes (apelido, porta, senhas, servidor de retransmissão) são os netplay_* do RetroArch;
 * salas públicas vêm de lobby.libretro.com; na rede local, as partidas são achadas pela mesma
 * pergunta por broadcast que o RetroArch usa (UDP 55435, "RANQ" -> "RANS").
 */
class PaginaNetplay : public QWidget {
    Q_OBJECT
public:
    explicit PaginaNetplay(QWidget *pai = nullptr);
    /** Relê os ajustes e os jogos (ao entrar na página). */
    void mostrar();

signals:
    /** Abrir o RetroArch com o jogo e os argumentos de netplay (a janela fecha o jogo aberto antes). */
    void jogar(const QString &jogo, const QString &core, const QStringList &extras);

private:
    struct Sala {
        QString jogador, pais, jogo, crc, nucleo, versaoNucleo, versaoRa, ip, ipRelay, sessao;
        int porta = 0, portaRelay = 0;
        qint64 id = 0;
        bool senha = false, conectavel = false;
    };
    struct Partida {   // anunciada na rede local
        QString jogador, nucleo, jogo, versaoRa, ip;
        int porta = 0;
        bool senha = false;
    };

    /** Liga/desliga a página; o menu sempre abre com ela desligada. Desligado, nada de netplay acontece pelo menu. */
    void ligar(bool ativo);
    QWidget *criarAjustes();
    QWidget *criarSalas();
    QWidget *criarHospedar();
    QWidget *criarRedeLocal();
    void lerAjustes();
    void atualizarSalas();
    /** Busca a lista de salas e espera (até 10 s); devolve false se não conseguiu. */
    bool buscarSalas(QList<Sala> &salas, QString *erro = nullptr);
    void mostrarSalas();
    void entrarNaSala();
    void procurarNaRede();
    void lerRespostas();
    void entrarNaRede();
    void hospedar();
    void hospedarAberto();
    /** Hospeda só para a rede local: sem anúncio público, sem relay e sem UPnP (só nessa abertura). */
    void hospedarNaRede();
    /** Arquivo do jogo com esse nome (sem extensão) nos recentes ou na pasta de jogos, ou "". */
    QString acharJogo(const QString &nome);
    QString acharCore(const QString &nomeNucleo) const;
    QStringList argsApelido() const;

    QPushButton *m_ligar;
    QLabel *m_avisoLigar;
    QWidget *m_conteudo;
    // ajustes
    QLineEdit *m_apelido, *m_senha, *m_senhaAssistir, *m_relayProprio;
    QSpinBox *m_porta, *m_maximo;
    QCheckBox *m_anunciar, *m_relay, *m_upnp;
    QComboBox *m_servidor;
    // salas públicas
    QNetworkAccessManager *m_rede;
    QTableWidget *m_tabela;
    QLineEdit *m_filtro;
    QCheckBox *m_soTenho, *m_soConectaveis;
    QLabel *m_estadoSalas;
    QList<Sala> m_salas;
    QHash<QString, QString> m_indice;   // nome do jogo em minúsculas -> arquivo
    bool m_indexado = false;
    // hospedar
    EscolhaJogo *m_jogoHospedar;
    QLabel *m_enderecos;
    // rede local
    QUdpSocket *m_udp = nullptr;
    QListWidget *m_achadas;
    QList<Partida> m_partidas;
    QLineEdit *m_ip;
    QSpinBox *m_portaLan;
    EscolhaJogo *m_jogoLan;
    EscolhaJogo *m_jogoLanHospedar;
    QLabel *m_enderecosLan;
    QLabel *m_estadoLan;
};
