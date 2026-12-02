// Translations: reading a language's file, finding a text in it, and keeping
// English where a translation would break a formatted text.
#include <stdio.h>
#include <string.h>

#include "check.h"
#include "lang.h"

static const char SPANISH[] =
    "# KaiJam in Spanish.\n"
    "language = Espa\xC3\xB1ol\n"
    "\n"
    "Downloads\n"
    "Descargas\n"
    "\n"
    "# A comment between two.\n"
    "%d episodes added to Downloads.\n"
    "Se agregaron %d episodios a Descargas.\n"
    "\n"
    "Downloading %d%%\n"
    "Descargando %d%%\n"
    "\n"
    "Press X again\\nto delete it.\n"
    "Pulsa X otra vez\\npara borrarlo.\n"
    "\n"
    "Bad: %s of %s\n"
    "Malo: %s\n"
    "\n"
    "Swapped %d %s\n"
    "Cambiado %s %d\n"
    "\n"
    "Untranslated\n"
    "\n"
    "Settings\r\n"
    "Configuraci\xC3\xB3n\r\n";

static void testLookup(void)
{
    langUseEnglish();
    CHECK(!strcmp(T("Downloads"), "Downloads") && !strcmp(langName(), "English"));
    CHECK(langLoadText(SPANISH, sizeof(SPANISH) - 1));
    CHECK(!strcmp(langName(), "Espa\xC3\xB1ol"));
    CHECK(!strcmp(T("Downloads"), "Descargas"));
    CHECK(!strcmp(T("%d episodes added to Downloads."), "Se agregaron %d episodios a Descargas."));
    CHECK(!strcmp(T("Downloading %d%%"), "Descargando %d%%"));
    CHECK(!strcmp(T("Press X again\nto delete it."), "Pulsa X otra vez\npara borrarlo."));  // \n in the file.
    CHECK(!strcmp(T("Settings"), "Configuraci\xC3\xB3n"));                               // Windows line ends.
    // A translation that would print other things than the English stays English.
    CHECK(!strcmp(T("Bad: %s of %s"), "Bad: %s of %s"));
    CHECK(!strcmp(T("Swapped %d %s"), "Swapped %d %s"));
    CHECK(!strcmp(T("Untranslated"), "Untranslated"));  // A pair without its second line.
    CHECK(!strcmp(T("Not in the file"), "Not in the file"));
    CHECK(T(NULL) == NULL && !strcmp(T(""), ""));
    langUseEnglish();
    CHECK(!strcmp(T("Downloads"), "Downloads"));
    CHECK(!langLoadText("no language line\n\nA\nB\n", 22));  // Without its name: not a translation.
}

static void testPlaceholders(void)
{
    CHECK(langSamePlaceholders("%d of %s", "%d de %s"));
    CHECK(langSamePlaceholders("100%% %.1f GB", "%.1f GB al 100%%"));
    CHECK(!langSamePlaceholders("%d of %s", "%s de %d"));
    CHECK(!langSamePlaceholders("%d", "%ld"));
    CHECK(!langSamePlaceholders("%d", "%d %d"));
    CHECK(langSamePlaceholders("%-12s|%5.2lf", "%-12s|%5.2lf"));
    CHECK(!langSamePlaceholders("text", "texto %n"));
}

// The eight languages in the app (data/lang_*.txt): each one loads, has its
// name, and gives its own words for the menus' (the siblings' same words).
static void testBuiltIn(void)
{
    static const struct {
        const char *id, *name, *settings, *exit;
    } LANGS[] = {
        {"es", "Español (Latinoamérica)", "Ajustes", "¿Salir de KaiJam?"},
        {"fr", "Français", "Paramètres", NULL},
        {"it", "Italiano", "Impostazioni", NULL},
        {"pt", "Português (Brasil)", "Configurações", NULL},
        {"de", "Deutsch", "Einstellungen", NULL},
        {"ja", "日本語", "設定", NULL},
        {"ko", "한국어", "설정", NULL},
        {"zh", "简体中文", "设置", NULL},
    };
    static char text[1 << 18];
    for (size_t i = 0; i < sizeof(LANGS) / sizeof(LANGS[0]); i++) {
        char path[64];
        snprintf(path, sizeof(path), "../data/lang_%s.txt", LANGS[i].id);
        FILE *f = fopen(path, "rb");
        CHECK(f != NULL);
        if (!f)
            continue;
        size_t n = fread(text, 1, sizeof(text), f);
        fclose(f);
        CHECK(n > 0 && n < sizeof(text) && langLoadText(text, n));
        CHECK(!strcmp(langName(), LANGS[i].name) && !strcmp(T("Settings"), LANGS[i].settings));
        CHECK(!LANGS[i].exit || !strcmp(T("Exit KaiJam?"), LANGS[i].exit));
        CHECK(strcmp(T("Look for new versions"), "Look for new versions") != 0);
    }
    langUseEnglish();
    CHECK(!strcmp(T("Settings"), "Settings"));
}

void testLang(void)
{
    testLookup();
    testPlaceholders();
    testBuiltIn();
    langFreeAll();
}
