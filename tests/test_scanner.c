/**
 * @file test_scanner.c
 * @brief Rozsáhlá sada jednotkových a hraničních testů pro scanner (225 testů)
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 *
 * Překlad a spuštění (z kořene repozitáře):
 *   gcc -std=c11 -Wall -Wextra -g -Isrc tests/test_scanner.c src/scanner.c -o tests/test_scanner
 * ./tests/test_scanner
 *
 * Kontrola paměti (Valgrind - Linux/Merlin):
 *   valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes --error-exitcode=1
 * ./tests/test_scanner
 *
 */

#include "errors.h"
#include "scanner.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int tests_run = 0;
static int tests_failed = 0;

static FILE *open_mem_stream(const char *src)
{
    FILE *f = tmpfile();
    if (f != NULL)
    {
        fputs(src, f);
        rewind(f);
    }
    return f;
}

static void free_tok_mem(token *tok)
{
    if (tok->type == TOK_ID && tok->value.id_value != NULL)
    {
        free(tok->value.id_value);
        tok->value.id_value = NULL;
    }
    else if (tok->type == TOK_STRING && tok->value.string_value != NULL)
    {
        free(tok->value.string_value);
        tok->value.string_value = NULL;
    }
}

/* =========================================================================
 * Pomocné testovací makra a funkce
 * ========================================================================= */

/* Ověří, že první token ze vstupu má daný typ a vrátí ERR_OK */
static void assert_single_token(const char *input, token_type expected_type, const char *desc)
{
    tests_run++;
    FILE *f = open_mem_stream(input);
    scanner sc;
    scanner_init(&sc, f);
    token tok = {0};

    int rc = get_next_token(&sc, &tok);
    if (rc != ERR_OK || tok.type != expected_type)
    {
        tests_failed++;
        fprintf(stderr, "[FAIL] Test #%d (%s): input='%s' -> rc=%d (exp %d), type=%d (exp %d)\n",
                tests_run, desc, input, rc, ERR_OK, (int)tok.type, (int)expected_type);
    }

    free_tok_mem(&tok);
    scanner_destroy(&sc);
    fclose(f);
}

/* Ověří identifikátor a jeho přesný název */
static void assert_id_token(const char *input, const char *expected_id, const char *desc)
{
    tests_run++;
    FILE *f = open_mem_stream(input);
    scanner sc;
    scanner_init(&sc, f);
    token tok = {0};

    int rc = get_next_token(&sc, &tok);
    if (rc != ERR_OK || tok.type != TOK_ID || tok.value.id_value == NULL ||
        strcmp(tok.value.id_value, expected_id) != 0)
    {
        tests_failed++;
        fprintf(stderr, "[FAIL] Test #%d (%s): input='%s' -> rc=%d, type=%d, id='%s' (exp '%s')\n",
                tests_run, desc, input, rc, (int)tok.type,
                (tok.type == TOK_ID && tok.value.id_value) ? tok.value.id_value : "<null>",
                expected_id);
    }

    free_tok_mem(&tok);
    scanner_destroy(&sc);
    fclose(f);
}

/* Ověří celočíselný literál */
static void assert_int_token(const char *input, int expected_val, const char *desc)
{
    tests_run++;
    FILE *f = open_mem_stream(input);
    scanner sc;
    scanner_init(&sc, f);
    token tok = {0};

    int rc = get_next_token(&sc, &tok);
    if (rc != ERR_OK || tok.type != TOK_INT || tok.value.int_value != expected_val)
    {
        tests_failed++;
        fprintf(stderr, "[FAIL] Test #%d (%s): input='%s' -> rc=%d, type=%d, val=%d (exp %d)\n",
                tests_run, desc, input, rc, (int)tok.type,
                tok.type == TOK_INT ? tok.value.int_value : -999999, expected_val);
    }

    free_tok_mem(&tok);
    scanner_destroy(&sc);
    fclose(f);
}

/* Ověří desetinný literál */
static void assert_double_token(const char *input, double expected_val, const char *desc)
{
    tests_run++;
    FILE *f = open_mem_stream(input);
    scanner sc;
    scanner_init(&sc, f);
    token tok = {0};

    int rc = get_next_token(&sc, &tok);
    double diff = (tok.type == TOK_DOUBLE) ? fabs(tok.value.double_value - expected_val) : 1e9;
    if (rc != ERR_OK || tok.type != TOK_DOUBLE || diff > 1e-9)
    {
        tests_failed++;
        fprintf(stderr, "[FAIL] Test #%d (%s): input='%s' -> rc=%d, type=%d, val=%g (exp %g)\n",
                tests_run, desc, input, rc, (int)tok.type,
                tok.type == TOK_DOUBLE ? tok.value.double_value : -1.0, expected_val);
    }

    free_tok_mem(&tok);
    scanner_destroy(&sc);
    fclose(f);
}

/* Ověří řetězcový literál */
static void assert_string_token(const char *input, const char *expected_str, const char *desc)
{
    tests_run++;
    FILE *f = open_mem_stream(input);
    scanner sc;
    scanner_init(&sc, f);
    token tok = {0};

    int rc = get_next_token(&sc, &tok);
    if (rc != ERR_OK || tok.type != TOK_STRING || tok.value.string_value == NULL ||
        strcmp(tok.value.string_value, expected_str) != 0)
    {
        tests_failed++;
        fprintf(stderr, "[FAIL] Test #%d (%s): input=%s -> rc=%d, type=%d, str='%s' (exp '%s')\n",
                tests_run, desc, input, rc, (int)tok.type,
                (tok.type == TOK_STRING && tok.value.string_value) ? tok.value.string_value
                                                                   : "<null>",
                expected_str);
    }

    free_tok_mem(&tok);
    scanner_destroy(&sc);
    fclose(f);
}

/* Ověří, že čtení vstupu skončí lexikální chybou (na prvním nebo dalším tokenu) */
static void assert_lex_error(const char *input, const char *desc)
{
    tests_run++;
    FILE *f = open_mem_stream(input);
    scanner sc;
    scanner_init(&sc, f);
    token tok = {0};

    int rc = ERR_OK;
    for (int safety = 0; safety < 64; safety++)
    {
        memset(&tok, 0, sizeof(tok));
        rc = get_next_token(&sc, &tok);
        if (rc != ERR_OK)
        {
            break;
        }
        free_tok_mem(&tok);
        if (tok.type == TOK_EOF)
        {
            break;
        }
    }

    if (rc != ERR_LEXICAL)
    {
        tests_failed++;
        fprintf(stderr, "[FAIL] Test #%d (%s): input='%s' -> rc=%d (ocekavano ERR_LEXICAL=%d)\n",
                tests_run, desc, input, rc, ERR_LEXICAL);
    }

    scanner_destroy(&sc);
    fclose(f);
}

/* Ověří přesnou sekvenci typů tokenů */
static void assert_token_sequence(const char *input, const token_type *expected, size_t count,
                                  const char *desc)
{
    tests_run++;
    FILE *f = open_mem_stream(input);
    scanner sc;
    scanner_init(&sc, f);
    token tok = {0};

    bool ok = true;
    for (size_t i = 0; i < count; i++)
    {
        memset(&tok, 0, sizeof(tok));
        int rc = get_next_token(&sc, &tok);
        if (rc != ERR_OK || tok.type != expected[i])
        {
            ok = false;
            fprintf(stderr,
                    "[FAIL] Test #%d (%s): krok %zu -> rc=%d, type=%d (ocekavano type=%d)\n",
                    tests_run, desc, i, rc, (int)tok.type, (int)expected[i]);
            free_tok_mem(&tok);
            break;
        }
        free_tok_mem(&tok);
    }

    if (!ok)
    {
        tests_failed++;
    }

    scanner_destroy(&sc);
    fclose(f);
}

/* Ověří pravdivostní literál (TOK_BOOL) a jeho hodnotu */
static void assert_bool_token(const char *input, bool expected_val, const char *desc)
{
    tests_run++;
    FILE *f = open_mem_stream(input);
    scanner sc;
    scanner_init(&sc, f);
    token tok = {0};

    int rc = get_next_token(&sc, &tok);
    if (rc != ERR_OK || tok.type != TOK_BOOL || tok.value.bool_value != expected_val)
    {
        tests_failed++;
        fprintf(stderr, "[FAIL] Test #%d (%s): input='%s' -> rc=%d, type=%d, val=%d (exp %d)\n",
                tests_run, desc, input, rc, (int)tok.type,
                tok.type == TOK_BOOL ? (int)tok.value.bool_value : -1, (int)expected_val);
    }

    free_tok_mem(&tok);
    scanner_destroy(&sc);
    fclose(f);
}

/* =========================================================================
 * 1. OPERÁTORY, ODDĚLOVAČE A @main (20 testů)
 * ========================================================================= */
static void test_section_operators(void)
{
    assert_single_token("(", TOK_LPAR, "LPAR");
    assert_single_token(")", TOK_RPAR, "RPAR");
    assert_single_token("+", TOK_PLUS, "PLUS");
    assert_single_token("-", TOK_MINUS, "MINUS");
    assert_single_token("*", TOK_STAR, "STAR");
    assert_single_token("/", TOK_SLASH, "SLASH");
    assert_single_token("==", TOK_EQ, "EQ");
    assert_single_token("!=", TOK_NEQ, "NEQ");
    assert_single_token("<=", TOK_LE, "LE");
    assert_single_token(">=", TOK_GE, "GE");
    assert_single_token("<", TOK_LT, "LT");
    assert_single_token(">", TOK_GT, "GT");
    assert_single_token(",", TOK_COMMA, "COMMA");
    assert_single_token("=", TOK_ASSIGN, "ASSIGN");
    assert_single_token(":", TOK_COLON, "COLON");
    assert_single_token(";", TOK_SEMI, "SEMI");
    assert_single_token(".", TOK_PERIOD, "PERIOD samostatna");
    assert_single_token(".a", TOK_PERIOD, "PERIOD pred identifikátorem");
    assert_single_token("@main", TOK_MAIN, " anotace @main");

    const token_type seq[] = {TOK_EQ,  TOK_EQ,   TOK_LT,    TOK_LE,   TOK_GT,    TOK_GE,
                              TOK_NEQ, TOK_PLUS, TOK_MINUS, TOK_STAR, TOK_SLASH, TOK_EOF};
    assert_token_sequence("====< <= > >= !=+-*/", seq, sizeof(seq) / sizeof(seq[0]),
                          "Slepene operatory bez mezer");
}

/* =========================================================================
 * 2. KLÍČOVÁ SLOVA VS. IDENTIFIKÁTORY (30 testů)
 * ========================================================================= */
static void test_section_keywords(void)
{
    /* Všech 22 klíčových slov */
    assert_single_token("if", TOK_KW_IF, "kw if");
    assert_single_token("else", TOK_KW_ELSE, "kw else");
    assert_single_token("while", TOK_KW_WHILE, "kw while");
    assert_single_token("return", TOK_KW_RETURN, "kw return");
    assert_single_token("def", TOK_KW_DEF, "kw def");
    assert_single_token("do", TOK_KW_DO, "kw do");
    assert_single_token("then", TOK_KW_THEN, "kw then");
    assert_single_token("import", TOK_KW_IMPORT, "kw import");
    assert_single_token("Int", TOK_KW_INT, "kw Int");
    assert_single_token("Double", TOK_KW_DOUBLE, "kw Double");
    assert_single_token("String", TOK_KW_STRING, "kw String");
    assert_single_token("Unit", TOK_KW_UNIT, "kw Unit");
    assert_single_token("val", TOK_KW_VAL, "kw val");
    assert_single_token("var", TOK_KW_VAR, "kw var");
    assert_single_token("Boolean", TOK_KW_BOOLEAN, "kw Boolean");
    assert_single_token("case", TOK_KW_CASE, "kw case");
    assert_single_token("class", TOK_KW_CLASS, "kw class");
    assert_single_token("extension", TOK_KW_EXTENSION, "kw extension");
    assert_single_token("for", TOK_KW_FOR, "kw for");
    assert_single_token("List", TOK_KW_LIST, "kw List");
    assert_single_token("match", TOK_KW_MATCH, "kw match");
    assert_single_token("type", TOK_KW_TYPE, "kw type");

    /* Case-sensitivity a prefixy klíčových slov (musí být TOK_ID) */
    assert_id_token("IF", "IF", "IF velkymi pismeny je ID");
    assert_id_token("If", "If", "If s velkym I je ID");
    assert_id_token("int", "int", "int s malym i je ID");
    assert_id_token("double", "double", "double s malym d je ID");
    assert_id_token("string", "string", "string s malym s je ID");
    assert_id_token("unit", "unit", "unit s malym u je ID");
    assert_id_token("boolean", "boolean", "boolean s malym b je ID");
    assert_id_token("while1", "while1", "while1 je ID");
}

/* =========================================================================
 * 3. IDENTIFIKÁTORY A PODTRŽÍTKA (20 testů)
 * ========================================================================= */
static void test_section_identifiers(void)
{
    assert_id_token("a", "a", "Jednopismenne ID");
    assert_id_token("Z", "Z", "Jednopismenne velke ID");
    assert_id_token("_a", "_a", "ID zacinajici podtrzitkem a pismenem");
    assert_id_token("_1", "_1", "ID zacinajici podtrzitkem a cislici");
    assert_id_token("__", "__", "Dve podtrzitka jsou platne ID");
    assert_id_token("___", "___", "Tri podtrzitka jsou platne ID");
    assert_id_token("_a_b_c_1_2_3_", "_a_b_c_1_2_3_", "Komplexni ID s podtrzitky");
    assert_id_token("camelCaseId123", "camelCaseId123", "CamelCase ID");
    assert_id_token("iff", "iff", "iff je ID");
    assert_id_token("def_", "def_", "def_ je ID");
    assert_id_token("_def", "_def", "_def je ID");
    assert_id_token("main", "main", "main bez zavinace je bezne ID");
    assert_id_token("x0", "x0", "ID s nulou");

    /* Dlouhý identifikátor přesahující DSTR_INIT_CAP (16) */
    assert_id_token("velmi_dlouhy_identifikator_ktery_vynuti_realloc_bufferu_1234567890",
                    "velmi_dlouhy_identifikator_ktery_vynuti_realloc_bufferu_1234567890",
                    "Dlouhe ID (realloc dstring)");

    /* Samotné podtržítko '_' NENÍ platný identifikátor */
    assert_lex_error("_", "Samotne podtrzitko na konci souboru");
    assert_lex_error("_ ", "Samotne podtrzitko pred mezerou");
    assert_lex_error("_+", "Samotne podtrzitko pred operatorem +");
    assert_lex_error("_)", "Samotne podtrzitko pred )");
    assert_lex_error("_,", "Samotne podtrzitko pred carkou");
    assert_lex_error("_\n", "Samotne podtrzitko pred koncem radku");
}

/* =========================================================================
 * 4. CELÁ ČÍSLA - TOK_INT A CHYBY (25 testů)
 * ========================================================================= */
static void test_section_integers(void)
{
    assert_int_token("0", 0, "Nula");
    assert_int_token("1", 1, "Jednicka");
    assert_int_token("9", 9, "Devitka");
    assert_int_token("42", 42, "Bezne cislo 42");
    assert_int_token("123456789", 123456789, "Velke cislo");
    assert_int_token("1_000", 1000, "Cislo s jednim podtrzitkem");
    assert_int_token("1_000_000", 1000000, "Cislo s vice podtrzitky");
    assert_int_token("1__2", 12, "Cislo s dvojitym podtrzitkem (povoleno v SCAN_INT)");
    assert_int_token("9___9", 99, "Cislo s trojitym podtrzitkem");

    /* Rozpad čísla a bezprostředně následujícího identifikátoru (např. 123abc -> INT(123), ID(abc))
     */
    const token_type seq1[] = {TOK_INT, TOK_ID, TOK_EOF};
    assert_token_sequence("123abc", seq1, 3, "123abc jsou dva tokeny INT a ID");

    const token_type seq2[] = {TOK_INT, TOK_PLUS, TOK_INT, TOK_EOF};
    assert_token_sequence("10+20", seq2, 4, "10+20 bez mezer");

    /* Neplatná celá čísla */
    assert_lex_error("00", "Vedouci nula 00");
    assert_lex_error("01", "Vedouci nula 01");
    assert_lex_error("09", "Vedouci nula 09");
    assert_lex_error("007", "Vedouci nuly 007");
    assert_lex_error("123_", "Podtrzitko na konci cisla (EOF)");
    assert_lex_error("123_ ", "Podtrzitko na konci cisla pred mezerou");
    assert_lex_error("123_+", "Podtrzitko na konci cisla pred +");
    assert_lex_error("123_a", "Podtrzitko v cisle nasledovane pismenem");
    assert_lex_error("0_", "Nula s koncovym podtrzitkem");
    assert_lex_error("1_.0", "Podtrzitko tesne pred desetinnou teckou");
    assert_lex_error("1_e5", "Podtrzitko tesne pred exponentem e");
    assert_lex_error("1_E5", "Podtrzitko tesne pred exponentem E");
    assert_lex_error("99_\n", "Podtrzitko pred odřádkováním");
    assert_lex_error("0_0", "Nula s podtrzitkem 0_0 (nepovolena vedouci nula)");

    /* Ověření, že celé číslo s příponou 'd' se lexikálně rozpadne na číslo a identifikátor */
    const token_type seq_10d[] = {TOK_INT, TOK_ID, TOK_EOF};
    assert_token_sequence("10d", seq_10d, 3, "Cele cislo 10 s priponou 'd' -> INT(10) a ID(d)");
}

/* =========================================================================
 * 5. DESETINNÁ ČÍSLA - TOK_DOUBLE A CHYBY (35 testů)
 * ========================================================================= */
static void test_section_doubles(void)
{
    assert_double_token("0.0", 0.0, "0.0");
    assert_double_token("0.5", 0.5, "0.5");
    assert_double_token("3.14159", 3.14159, "3.14159");
    assert_double_token(".5", 0.5, "Zacatek teckou .5");
    assert_double_token(".0", 0.0, "Zacatek teckou .0");
    assert_double_token(".12345", 0.12345, "Zacatek teckou .12345");
    assert_double_token("1_000.25", 1000.25, "Podtrzitko v cele casti");
    assert_double_token("10.2_5", 10.25, "Podtrzitko v desetinne casti");
    assert_double_token(".1_2_3", 0.123, "Zacatek teckou s podtrzitky");

    /* Exponenty */
    assert_double_token("1e0", 1.0, "1e0");
    assert_double_token("1E0", 1.0, "1E0");
    assert_double_token("1e5", 1e5, "1e5");
    assert_double_token("1e+5", 1e5, "1e+5");
    assert_double_token("1e-5", 1e-5, "1e-5");
    assert_double_token("2.5e3", 2500.0, "2.5e3");
    assert_double_token("2.5E-2", 0.025, "2.5E-2");
    assert_double_token("2.5e+2", 250.0, "2.5e+2");
    assert_double_token(".5e2", 50.0, ".5e2");
    assert_double_token("0.0e0", 0.0, "0.0e0");
    assert_double_token("1e1_0", 1e10, "Podtrzitko v exponentu 1e1_0");

    /* Přípona d / D */
    assert_double_token("1.5d", 1.5, "1.5d s malym d");
    assert_double_token("1.5D", 1.5, "1.5D s velkym D");
    assert_double_token(".5d", 0.5, ".5d");
    assert_double_token("1e3d", 1000.0, "1e3d");

    /* Neplatná desetinná čísla */
    assert_lex_error("1.", "Samotna tecka za cislem 1. (EOF)");
    assert_lex_error("1. ", "Samotna tecka za cislem 1. pred mezerou");
    assert_lex_error("1.a", "Volani metody na int 1.a je v zakladu lex error");
    assert_lex_error("1._2", "Podtrzitko hned za teckou 1._2");
    assert_lex_error("1.2_", "Podtrzitko na konci desetinneho cisla");
    assert_lex_error("1e", "Chybejici exponent 1e");
    assert_lex_error("1E", "Chybejici exponent 1E");
    assert_lex_error("1e+", "Chybejici cislice po 1e+");
    assert_lex_error("1e-", "Chybejici cislice po 1e-");
    assert_lex_error("1e_2", "Podtrzitko hned za e");
    assert_lex_error("1e+_2", "Podtrzitko hned za e+");

    /* Testy neplatných vedoucích nul před desetinnou tečkou a podtržítkem */
    assert_lex_error("00.5", "Desetinne cislo s nepovolenou vedouci nulou (00.5)");

    /* Záleží na pravidlech vašeho projektu - pokud 0_1 není povoleno, použij toto: */
    assert_lex_error("0_1", "Nula nasledovana podtrzitkem (0_1) - lexikalni chyba");
}

/* =========================================================================
 * 6. JEDNOŘÁDKOVÉ ŘETĚZCE A ESCAPE SEKVENCE (25 testů)
 * ========================================================================= */
static void test_section_single_line_strings(void)
{
    assert_string_token("\"\"", "", "Prazdny retezec");
    assert_string_token("\"a\"", "a", "Jednoznakovy retezec");
    assert_string_token("\"ahoj svete\"", "ahoj svete", "Bezny retezec");
    assert_string_token("\"123456789012345678901234567890\"", "123456789012345678901234567890",
                        "Dlouhy retezec nad 16 znaku");

    /* Platné escape sekvence: \n, \t, \r, \", \\ */
    assert_string_token("\"\\n\"", "\n", "Escape \\n");
    assert_string_token("\"\\t\"", "\t", "Escape \\t");
    assert_string_token("\"\\r\"", "\r", "Escape \\r");
    assert_string_token("\"\\\"\"", "\"", "Escape uvozovka \\\"");
    assert_string_token("\"\\\\\"", "\\", "Escape lomitko \\\\");
    assert_string_token("\"a\\nb\\tc\\\"d\\\\e\\rf\"", "a\nb\tc\"d\\e\rf",
                        "Kombinace vsech escape sekvenci");
    assert_string_token("\"// neni komentar\"", "// neni komentar",
                        "Komentar uvnitr retezce se ignoruje");
    assert_string_token("\"/* ani toto */\"", "/* ani toto */", "Blokovy komentar uvnitr retezce");

    /* Prázdný řetězec následovaný dalším tokenem (kontrola ungetc po "") */
    const token_type seq[] = {TOK_STRING, TOK_COMMA, TOK_INT, TOK_EOF};
    assert_token_sequence("\"\", 10", seq, 4, "Prazdny retezec pred carkou");

    /* Neplatné jednořádkové řetězce */
    assert_lex_error("\"", "Neukončena uvozovka na EOF");
    assert_lex_error("\"neukonceny", "Neukonceny retezec na EOF");
    assert_lex_error("\"radek1\nradek2\"", "Odřádkování uvnitr jednoradkoveho retezce");
    assert_lex_error("\"\\a\"", "Neplatny escape \\a");
    assert_lex_error("\"\\0\"", "Neplatny escape \\0");
    assert_lex_error("\"\\x41\"", "Neplatny escape \\x");
    assert_lex_error("\"\\u0020\"", "Neplatny escape \\u");
    assert_lex_error("\"\\\"", "Escape uvozovka a pak neukonceny retezec");
    assert_lex_error("\"\\'", "Neplatny escape apostrof");
    assert_lex_error("\"\\ ", "Lomitko s mezerou");
    assert_lex_error("\"\\", "Lomitko tesne pred EOF");
    assert_lex_error("\"\\\n\"", "Lomitko pred novym radkem");
}

/* =========================================================================
 * 7. VÍCEŘÁDKOVÉ ŘETĚZCE """...""" (15 testů)
 * ========================================================================= */
static void test_section_multiline_strings(void)
{
    assert_string_token("\"\"\"\"\"\"", "", "Prazdny viceradkovy retezec");
    assert_string_token("\"\"\"ahoj\"\"\"", "ahoj", "Jednoradkovy obsah v \"\"\"");
    assert_string_token("\"\"\"radek1\nradek2\"\"\"", "radek1\nradek2",
                        "Viceradkovy retezec s \\n");
    assert_string_token("\"\"\"a\nb\nc\"\"\"", "a\nb\nc", "Tri radky v \"\"\"");

    /* Ve víceřádkovém řetězci se escape sekvence NEVYHODNOCUJÍ (raw string) */
    assert_string_token("\"\"\"\\n\\t\\\\\"\"\"", "\\n\\t\\\\",
                        "Raw string nevyhodnocuje \\n ani \\t");

    /* Uvozovky uvnitř víceřádkového řetězce */
    assert_string_token("\"\"\"jedna \" uvozovka\"\"\"", "jedna \" uvozovka",
                        "Jedna uvozovka uvnitr \"\"\"");
    assert_string_token("\"\"\"dve \"\" uvozovky\"\"\"", "dve \"\" uvozovky",
                        "Dve uvozovky uvnitr \"\"\"");

    /* Více než 3 uvozovky na konci (např. 4 nebo 5 uvozovek) */
    assert_string_token("\"\"\"text\"\"\"\"", "text\"", "Ctyri uvozovky na konci -> 1 soucasti");
    assert_string_token("\"\"\"text\"\"\"\"\"", "text\"\"", "Pet uvozovek na konci -> 2 soucasti");

    /* Sledování čísla řádku po víceřádkovém řetězci */
    {
        tests_run++;
        FILE *f = open_mem_stream("\"\"\"r1\nr2\nr3\"\"\"\nx");
        scanner sc;
        scanner_init(&sc, f);
        token t1 = {0}, t2 = {0};
        int rc1 = get_next_token(&sc, &t1);
        int rc2 = get_next_token(&sc, &t2);
        if (rc1 != ERR_OK || rc2 != ERR_OK || t2.type != TOK_ID || t2.line != 4)
        {
            tests_failed++;
            fprintf(stderr, "[FAIL] Test #%d (Line count po multiline stringu): line=%d (exp 4)\n",
                    tests_run, t2.line);
        }
        free_tok_mem(&t1);
        free_tok_mem(&t2);
        scanner_destroy(&sc);
        fclose(f);
    }

    /* Neukončené víceřádkové řetězce */
    assert_lex_error("\"\"\"", "Pouze oteviraci \"\"\" a EOF");
    assert_lex_error("\"\"\"neukonceno", "Neukonceny multiline string");
    assert_lex_error("\"\"\"radek1\nradek2", "Neukonceny multiline string s \\n");

    /* Víceřádkový řetězec následovaný dalším tokenem */
    const token_type seq[] = {TOK_STRING, TOK_PLUS, TOK_STRING, TOK_EOF};
    assert_token_sequence("\"\"\"a\"\"\" + \"b\"", seq, 4, "Multiline string + bezny string");
    assert_token_sequence("\"\"\"\"\"\"+\"\"\"\"\"\"", seq, 4, "Dva prazdne multiline stringy");

    /* Testy pro kritickou chybu s EOF hned za vnitřní uvozovkou (prevence nekonečné smyčky) */
    assert_lex_error("\"\"\"ahoj\"", "Multiline string s 1 uvozovkou a naslednym EOF");
    assert_lex_error("\"\"\"ahoj\"\"", "Multiline string se 2 uvozovkami a naslednym EOF");

    /* Testy znaku bezprostředně nalepeného za vnitřní uvozovkou (zda se znak 'b' neztratí nebo
     * nerozbije cyklus) */
    assert_string_token("\"\"\"a\"b\"\"\"", "a\"b",
                        "Znak 'b' bezprostredne za 1 vnitrni uvozovkou");
    assert_string_token("\"\"\"a\"\"b\"\"\"", "a\"\"b",
                        "Znak 'b' bezprostredne za 2 vnitrnimi uvozovkami");
}

/* =========================================================================
 * 8. KOMENTÁŘE - ŘÁDKOVÉ, BLOKOVÉ A VNOŘENÉ (20 testů)
 * ========================================================================= */
static void test_section_comments(void)
{
    assert_single_token("// komentar\n", TOK_EOF, "Samotny radkovy komentar s \\n");
    assert_single_token("// komentar bez konce radku", TOK_EOF, "Radkovy komentar do EOF");
    assert_single_token("/* blokovy */", TOK_EOF, "Samotny blokovy komentar");
    assert_single_token("/* /* vnoreny */ */", TOK_EOF, "Vnoreny blokovy komentar 2 urovne");
    assert_single_token("/* /* /* hluboky */ */ */", TOK_EOF, "Vnoreny blokovy komentar 3 urovne");
    assert_single_token("/* a /* b */ c /* d */ e */", TOK_EOF, "Dva vnorene komentare vedle sebe");
    assert_single_token("/**/", TOK_EOF, "Prazdny blokovy komentar /**/");
    assert_single_token("/***/", TOK_EOF, "Blokovy komentar se tremi hvezdickami /***/");

    /* Kód kolem jednořádkového blokového komentáře */
    const token_type seq1[] = {TOK_INT, TOK_PLUS, TOK_INT, TOK_EOF};
    assert_token_sequence("10 /* komentar uprostred */ + 20", seq1, 4,
                          "Jednoradkovy blokovy komentar uprostred vyrazu");

    /* Víceřádkový blokový komentář – za jeho koncem na témže řádku smí být jen whitespace/komentář
     */
    assert_token_sequence("10\n/* radek 1\n   radek 2 */   \n+ 20", seq1, 4,
                          "Viceradkovy komentar nasledovany mezerami a \\n");
    assert_token_sequence("10\n/* radek 1\n   radek 2 */ // radkovy za blokovym\n+ 20", seq1, 4,
                          "Viceradkovy komentar nasledovany // komentarem");
    assert_token_sequence("10\n/* radek 1\n   radek 2 */ /* dalsi */ \n+ 20", seq1, 4,
                          "Viceradkovy komentar nasledovany dalsim blokovym");

    /* Kód na stejném řádku ZA víceřádkovým komentářem je v tomto scanneru ERR_LEXICAL! */
    assert_lex_error("/* radek 1\n   radek 2 */ 42\n",
                     "Kod na stejnem radku za viceradkovym komentarem je ERR_LEXICAL");
    assert_lex_error("/* radek 1\n   radek 2 */ / 42\n",
                     "Lomitko za viceradkovym komentarem je ERR_LEXICAL");

    /* Neukončené blokové komentáře */
    assert_lex_error("/*", "Neukonceny /*");
    assert_lex_error("/* text *", "Neukonceny /* s hvezdickou na konci");
    assert_lex_error("/* /* vnoreny */", "Neukonceny vnoreny komentar (1 ze 2 uzavren)");
    assert_lex_error("/* /* /* tri */ */", "Neukonceny vnoreny komentar (2 ze 3 uzavreny)");
    assert_lex_error("/* \n * \n", "Neukonceny viceradkovy komentar");
    assert_lex_error("10 + /* neukonceno", "Neukonceny komentar po platnem tokenu");
}

/* =========================================================================
 * 9. ODSAZENÍ (INDENT / DEDENT) A ZÁVORKY (20 testů)
 * ========================================================================= */
static void test_section_indentation(void)
{
    /* 1. Základní INDENT a DEDENT */
    const token_type seq1[] = {TOK_KW_IF, TOK_ID,     TOK_KW_THEN, TOK_INDENT,
                               TOK_ID,    TOK_DEDENT, TOK_ID,      TOK_EOF};
    assert_token_sequence("if a then\n  b\nc\n", seq1, 8, "Zakladni INDENT a DEDENT");

    /* 2. Dvojitý vnořený INDENT a dvojitý DEDENT najednou */
    const token_type seq2[] = {TOK_ID,     TOK_INDENT, TOK_ID, TOK_INDENT, TOK_ID,
                               TOK_DEDENT, TOK_DEDENT, TOK_ID, TOK_EOF};
    assert_token_sequence("a\n  b\n    c\nd\n", seq2, 9, "Dvojity DEDENT na jeden skok");

    /* 3. Automatické vygenerování DEDENTů na konci souboru (EOF) */
    const token_type seq3[] = {TOK_ID, TOK_INDENT, TOK_ID,     TOK_INDENT,
                               TOK_ID, TOK_DEDENT, TOK_DEDENT, TOK_EOF};
    assert_token_sequence("a\n  b\n    c", seq3, 8, "Dva DEDENTy pri dosazeni EOF");

    /* 4. Prázdné řádky a řádky s komentáři nemění odsazení */
    const token_type seq4[] = {TOK_ID, TOK_INDENT, TOK_ID, TOK_ID, TOK_DEDENT, TOK_EOF};
    assert_token_sequence("a\n      \n  // komentar\n  b\n    // jiny komentar\n  c\n", seq4, 6,
                          "Prazdne radky a komentare ignoruji odsazeni");

    /* 5. Špatný DEDENT na úroveň, která není na zásobníku -> ERR_LEXICAL */
    assert_lex_error("a\n    b\n  c\n", "DEDENT na neexistujici uroven (4 -> 2)");
    assert_lex_error("a\n  b\n   c\n d\n", "DEDENT na neexistujici uroven (2 -> 3 -> 1)");

    /* 6. Tabulátor v odsazení na začátku řádku -> ERR_LEXICAL */
    assert_lex_error("\ta\n", "Tabulator na zacatku radku");
    assert_lex_error("  \ta\n", "Mezery a tabulator na zacatku radku");

    /* 7. Tabulátor uprostřed řádku mezi tokeny JE povolen */
    const token_type seq5[] = {TOK_ID, TOK_PLUS, TOK_ID, TOK_EOF};
    assert_token_sequence("a\t+\tb", seq5, 4, "Tabulator uprostred radku je bily znak");

    /* 8. Uvnitř závorek (paren_depth > 0) se negeneruje INDENT ani DEDENT,
     *    ale nový řádek uvnitř závorek musí být odsazen víc než current_indent (nebo začínat ')')!
     */
    const token_type seq6a[] = {TOK_ID, TOK_LPAR, TOK_INT, TOK_COMMA, TOK_INT, TOK_RPAR, TOK_EOF};
    assert_token_sequence("foo(\n  1,\n  2\n)", seq6a, 7,
                          "Novy radek v zavorkach s vetsim odsazenim negeneruje INDENT");

    /* 9. Uzavírací závorka ')' na začátku nového řádku smí mít stejné odsazení jako blok */
    const token_type seq6b[] = {TOK_ID, TOK_LPAR, TOK_INT, TOK_RPAR, TOK_EOF};
    assert_token_sequence("foo(\n  1\n)", seq6b, 5, "Uzaviraci ')' na urovni 0");

    /* 10. Nedostatečné odsazení uvnitř závorek -> ERR_LEXICAL */
    assert_lex_error("foo(\n1\n)", "Argument v zavorkach na novem radku bez odsazeni (uroven 0)");
    assert_lex_error("a\n  foo(\n  1\n  )",
                     "Argument v zavorkach se stejnym odsazenim jako blok (uroven 2)");

    /* 11. Vnořené závorky ((...)) */
    const token_type seq7[] = {TOK_LPAR, TOK_LPAR, TOK_INT, TOK_RPAR, TOK_RPAR, TOK_EOF};
    assert_token_sequence("(\n  (\n    1\n  )\n)", seq7, 6, "Vnorene zavorky pres vice radku");

    /* 12. Samotné prázdné řádky na začátku souboru */
    assert_single_token("\n\n   \n\n42", TOK_INT, "Prazdne radky s mezerami pred prvnim tokenem");

    /* 13. Windows konce řádků CRLF (\r\n) */
    assert_token_sequence(
        "a\r\n  b\r\nc\r\n",
        (const token_type[]){TOK_ID, TOK_INDENT, TOK_ID, TOK_DEDENT, TOK_ID, TOK_EOF}, 6,
        "CRLF konce radku s INDENT/DEDENT");

    /* 14. Více úrovní odsazení (test realokace indent_stack nad 16 úrovní) */
    const char *deep_indent =
        "l0\n l1\n  l2\n   l3\n    l4\n     l5\n      l6\n       l7\n        l8\n"
        "         l9\n          l10\n           l11\n            l12\n             l13\n"
        "              l14\n               l15\n                l16\n                 l17\n";
    tests_run++;
    {
        FILE *f = open_mem_stream(deep_indent);
        scanner sc;
        scanner_init(&sc, f);
        token tok = {0};
        int rc = ERR_OK;
        int indents = 0, dedents = 0;
        while ((rc = get_next_token(&sc, &tok)) == ERR_OK && tok.type != TOK_EOF)
        {
            if (tok.type == TOK_INDENT)
                indents++;
            if (tok.type == TOK_DEDENT)
                dedents++;
            free_tok_mem(&tok);
        }
        if (rc != ERR_OK || indents != 17 || dedents != 17)
        {
            tests_failed++;
            fprintf(stderr,
                    "[FAIL] Test #%d (Realloc indent_stack 17 urovni): rc=%d, in=%d, de=%d\n",
                    tests_run, rc, indents, dedents);
        }
        scanner_destroy(&sc);
        fclose(f);
    }

    /* 15. Neplatné znaky na vstupu */
    assert_lex_error("@", "Samotny zavinac");
    assert_lex_error("@ main", "Zavinac s mezerou pred main");
    assert_lex_error("@foo", "Neznama anotace @foo");

    /* Komentář bez \n na konci souboru na odsazeném řádku */
    const token_type seq_cmt_eof[] = {TOK_ID, TOK_INDENT, TOK_ID, TOK_DEDENT, TOK_EOF};
    assert_token_sequence(
        "a\n  b\n  // eof komentar", seq_cmt_eof, 5,
        "Odsazeny radkovy komentar bez \\n na konci souboru (DEDENT musi projit)");
}

/* =========================================================================
 * 10. PŘÍZNAK had_newline A ČÍSLOVÁNÍ ŘÁDKŮ (15 testů)
 * ========================================================================= */
static void test_section_had_newline(void)
{
    /* 1. První token na prvním řádku nemá had_newline */
    {
        tests_run++;
        FILE *f = open_mem_stream("a b\nc d");
        scanner sc;
        scanner_init(&sc, f);
        token t[4] = {0};
        for (int i = 0; i < 4; i++)
            get_next_token(&sc, &t[i]);

        if (t[0].had_newline != false || t[1].had_newline != false || t[2].had_newline != true ||
            t[3].had_newline != false || t[0].line != 1 || t[2].line != 2)
        {
            tests_failed++;
            fprintf(stderr, "[FAIL] Test #%d: had_newline u 'a b\\nc d'\n", tests_run);
        }
        for (int i = 0; i < 4; i++)
            free_tok_mem(&t[i]);
        scanner_destroy(&sc);
        fclose(f);
    }

    /* 2. Po TOK_INDENT má i první reálný token na novém řádku had_newline == true */
    {
        tests_run++;
        FILE *f = open_mem_stream("a\n  b");
        scanner sc;
        scanner_init(&sc, f);
        token t_a = {0}, t_ind = {0}, t_b = {0};
        get_next_token(&sc, &t_a);
        get_next_token(&sc, &t_ind);
        get_next_token(&sc, &t_b);

        if (t_ind.type != TOK_INDENT || !t_ind.had_newline || t_b.type != TOK_ID ||
            !t_b.had_newline)
        {
            tests_failed++;
            fprintf(stderr, "[FAIL] Test #%d: TOK_INDENT i nasledujici token maji had_newline\n",
                    tests_run);
        }
        free_tok_mem(&t_a);
        free_tok_mem(&t_b);
        scanner_destroy(&sc);
        fclose(f);
    }

    /* 3. Uvnitř závorek funguje had_newline nezávisle (pro trailing comma: (10,\n)) */
    {
        tests_run++;
        FILE *f = open_mem_stream("(10,\n)");
        scanner sc;
        scanner_init(&sc, f);
        token t_lpar = {0}, t_int = {0}, t_comma = {0}, t_rpar = {0};
        get_next_token(&sc, &t_lpar);
        get_next_token(&sc, &t_int);
        get_next_token(&sc, &t_comma);
        get_next_token(&sc, &t_rpar);

        if (t_int.had_newline != false || t_comma.had_newline != false ||
            t_rpar.had_newline != true)
        {
            tests_failed++;
            fprintf(stderr,
                    "[FAIL] Test #%d: Trailing comma (10,\\n) -> ')' musi mit had_newline\n",
                    tests_run);
        }
        scanner_destroy(&sc);
        fclose(f);
    }

    /* 4. Bez odřádkování před ')' v závorkách je had_newline == false */
    {
        tests_run++;
        FILE *f = open_mem_stream("(10, )");
        scanner sc;
        scanner_init(&sc, f);
        token t_lpar = {0}, t_int = {0}, t_comma = {0}, t_rpar = {0};
        get_next_token(&sc, &t_lpar);
        get_next_token(&sc, &t_int);
        get_next_token(&sc, &t_comma);
        get_next_token(&sc, &t_rpar);

        if (t_rpar.had_newline != false)
        {
            tests_failed++;
            fprintf(stderr, "[FAIL] Test #%d: (10, ) -> ')' nesmi mit had_newline\n", tests_run);
        }
        scanner_destroy(&sc);
        fclose(f);
    }

    /* 5. Řádkový komentář na konci řádku nastaví had_newline pro další token */
    {
        tests_run++;
        FILE *f = open_mem_stream("a // komentar\nb");
        scanner sc;
        scanner_init(&sc, f);
        token t1 = {0}, t2 = {0};
        get_next_token(&sc, &t1);
        get_next_token(&sc, &t2);
        if (!t2.had_newline || t2.line != 2)
        {
            tests_failed++;
            fprintf(stderr, "[FAIL] Test #%d: had_newline po // komentari\n", tests_run);
        }
        free_tok_mem(&t1);
        free_tok_mem(&t2);
        scanner_destroy(&sc);
        fclose(f);
    }

    /* 6. Víceřádkový blokový komentář nastaví had_newline pro další token */
    {
        tests_run++;
        FILE *f = open_mem_stream("a /* r1\nr2 */\nb");
        scanner sc;
        scanner_init(&sc, f);
        token t1 = {0}, t2 = {0};
        get_next_token(&sc, &t1);
        get_next_token(&sc, &t2);
        if (!t2.had_newline || t2.line != 3)
        {
            tests_failed++;
            fprintf(stderr, "[FAIL] Test #%d: had_newline po viceradkovem /* */\n", tests_run);
        }
        free_tok_mem(&t1);
        free_tok_mem(&t2);
        scanner_destroy(&sc);
        fclose(f);
    }

    /* 7. Jednořádkový blokový komentář NENASTAVÍ had_newline */
    {
        tests_run++;
        FILE *f = open_mem_stream("a /* inline */ b");
        scanner sc;
        scanner_init(&sc, f);
        token t1 = {0}, t2 = {0};
        get_next_token(&sc, &t1);
        get_next_token(&sc, &t2);
        if (t2.had_newline != false || t2.line != 1)
        {
            tests_failed++;
            fprintf(stderr, "[FAIL] Test #%d: inline /* */ nesmi nastavit had_newline\n",
                    tests_run);
        }
        free_tok_mem(&t1);
        free_tok_mem(&t2);
        scanner_destroy(&sc);
        fclose(f);
    }

    /* 8-15. Další neplatné znaky v jazyce */
    assert_lex_error("#", "Krizek #");
    assert_lex_error("$", "Dolar $");
    assert_lex_error("%", "Procento %");
    assert_lex_error("&", "Ampersand &");
    assert_lex_error("|", "Svislitko |");
    assert_lex_error("~", "Vlnovka ~");
}

static void test_section_boolthen(void)
{
    /* Samostatné operátory a literály */
    assert_single_token("!", TOK_NOT, "NOT (!)");
    assert_single_token("&&", TOK_AND, "AND (&&)");
    assert_single_token("||", TOK_OR, "OR (||)");
    assert_bool_token("true", true, "Boolean literal true");
    assert_bool_token("false", false, "Boolean literal false");

    /* Identifikátory podobné true/false musí zůstat TOK_ID */
    assert_id_token("true1", "true1", "true1 je ID");
    assert_id_token("false_flag", "false_flag", "false_flag je ID");
    assert_id_token("True", "True", "True s velkym T je ID");
    assert_id_token("FALSE", "FALSE", "FALSE velkymi pismeny je ID");
    assert_id_token("_true", "_true", "_true je ID");

    /* Sekvence a rozlišení ! vs !=, slepené operátory bez mezer */
    const token_type seq_neq[] = {TOK_ID, TOK_NEQ, TOK_ID, TOK_EOF};
    assert_token_sequence("a!=b", seq_neq, 4, "a!=b bez mezer (NEQ)");

    const token_type seq_not[] = {TOK_NOT, TOK_ID, TOK_EOF};
    assert_token_sequence("!a", seq_not, 3, "!a (NOT)");

    const token_type seq_not2[] = {TOK_NOT, TOK_NOT, TOK_ID, TOK_EOF};
    assert_token_sequence("!!a", seq_not2, 4, "!!a (dvojita negace)");

    const token_type seq_and_not[] = {TOK_ID, TOK_AND, TOK_NOT, TOK_ID, TOK_EOF};
    assert_token_sequence("a&&!b", seq_and_not, 5, "a&&!b bez mezer");

    const token_type seq_or[] = {TOK_ID, TOK_OR, TOK_ID, TOK_EOF};
    assert_token_sequence("a||b", seq_or, 4, "a||b bez mezer");

    const token_type seq_expr[] = {TOK_BOOL, TOK_AND, TOK_NOT, TOK_BOOL, TOK_OR,
                                   TOK_ID,   TOK_NEQ, TOK_ID,  TOK_EOF};
    assert_token_sequence("true&&!false||a!=b", seq_expr, 9,
                          "Kombinace true, false, &&, !, ||, !=");

    const token_type seq_par[] = {TOK_NOT, TOK_LPAR, TOK_ID, TOK_EQ, TOK_ID, TOK_RPAR, TOK_EOF};
    assert_token_sequence("!(a == b)", seq_par, 7, "Negace uzavorkovaneho vyrazu");

    /* Lexikální chyby (samotné & a |, liché počty) */
    assert_lex_error("&", "Samotne & na EOF");
    assert_lex_error("|", "Samotne | na EOF");
    assert_lex_error("& ", "Samotne & pred mezerou");
    assert_lex_error("| ", "Samotne | pred mezerou");
    assert_lex_error("a & b", "Jedno & ve vyrazu");
    assert_lex_error("a | b", "Jedno | ve vyrazu");
    assert_lex_error("a &&& b", "Tri & za sebou");
    assert_lex_error("a ||| b", "Tri | za sebou");
    assert_lex_error("&|", "Kombinace &|");
    assert_lex_error("|&", "Kombinace |&");
}

int main(void)
{
    test_section_operators();
    test_section_keywords();
    test_section_identifiers();
    test_section_integers();
    test_section_doubles();
    test_section_single_line_strings();
    test_section_multiline_strings();
    test_section_comments();
    test_section_indentation();
    test_section_had_newline();
    test_section_boolthen();

    printf("==================================================\n");
    printf("Scanner testy dokonceny: %d/%d proslo (%d selhalo)\n", tests_run - tests_failed,
           tests_run, tests_failed);
    printf("==================================================\n");

    return (tests_failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}