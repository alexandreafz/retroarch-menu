#pragma once

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

/**
 * Página "Núcleos": lista os núcleos do buildbot do libretro (.index-extended) com o nome e o sistema
 * tirados dos .info do RetroArch, e baixa, atualiza ou remove na pasta de núcleos (libretro_directory).
 */
class PaginaNucleos : public QWidget {
    Q_OBJECT
public:
    explicit PaginaNucleos(QWidget *pai = nullptr);
    /** Baixa a lista do servidor na primeira vez que a página aparece. */
    void mostrar();

signals:
    /** Um núcleo foi instalado ou removido (a lista de extensões de jogos muda). */
    void nucleosMudaram();

private:
    struct Remoto {
        QDate data;
        QString zip;   // "snes9x_libretro.so.zip"
    };
    void baixarLista();
    void preencher();
    void filtrar();
    void atualizarBotoes();
    void instalar(const QStringList &arquivos);   // fila de .so a baixar
    void proximo();
    void remover();
    QString pastaNucleos() const;

    QNetworkAccessManager *m_rede;
    QHash<QString, Remoto> m_remotos;   // "snes9x_libretro.so" -> data e zip
    QStringList m_fila;
    bool m_listaPedida = false;

    QLineEdit *m_busca;
    QCheckBox *m_soInstalados;
    QTreeWidget *m_lista;
    QPushButton *m_instalar, *m_remover, *m_atualizarTodos, *m_recarregar;
    QLabel *m_situacao;
};
