// traducao.h - interface em português (padrão) ou inglês
//
// T("texto em português") devolve o texto no idioma da interface. O idioma é o do sistema:
// português se o sistema estiver em português, senão inglês. A variável RETROARCH_MENU_IDIOMA
// (pt ou en) força um dos dois. As traduções ficam em i18n/en.tsv; depois de mudar o
// arquivo, rode tools/gerar_traducao.py para atualizar src/traducao_en.inc.
// N_("texto") só marca um texto para tradução (em tabelas); a tradução é feita depois com T().
#pragma once

#include <QLocale>
#include <QString>

#define N_(texto) texto

namespace Traducao {
/** A interface está em inglês? */
bool ingles();
/** Locale para datas e números (pt_BR ou en_US). */
QLocale local();
} // namespace Traducao

/** Texto da interface: o original em português ou a tradução em inglês. */
QString T(const char *pt);
/** Igual, com %n trocado por n (plurais escritos como "save(s)"). */
QString T(const char *pt, const char *, int n);
