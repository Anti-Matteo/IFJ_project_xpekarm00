/**
 * @file generator.c
 * @brief Implementácia generátoru cielového kódu IFJcode26
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Patrik Čierňava [xciernp00]
 */

/**
 * AI:
 * AI nástroje ktore som používal sú Gemini a Deepseek
 *
 * Vyslovene som zakázal generovať kód, ktorý by som mohol len prekopírovať. (Ak som sa dlho
 * nedokázal pohnúť tak som AI požiadal o postup) Väčšina mojich promptov znela: vysvetlil som môj
 * postup riešenia a od AI som chcel úprimné! (pri použití tohto konkretneho slova vám AI prestane
 * na všetko "pritakávať") zhodnotenie mojich myšlienok. Potom som napísal časť kódu alebo funkciu,
 * ktorú som mu následovne poslal na opätovné zhodnotenie a prípadné opravenie alebo doplnenie
 * chýbajúcich podmienok so zákazom generovania kódu. Taktiež som AI používal na úpravu/vytváranie
 * názvov premenných a funkcii (tak aby každá premenná nebola x,y,z.. )
 *
 * prompt: premenuj tuto funkciu, parametre a premenne z nej na nieco zmyslupne podla pdf co som ti
 * poslal. pozorne si prejdi kod a uprimne mi povec co si o tom myslis.. treba nieco
 * upravit/doplnit. Negeneruj kod. Vsetko vysvetluj.
 *
 * Najviac mi AI pomohlo pri písaní DOXYGEN komentárov. (tu som ho nechal generovať text ktory som
 * následovne nie príliš upravil a pridal k môjmu kódu)
 */

#include "generator.h"
#include "errors.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

/** Vstavané funkcie zo špecifikácie (4). */
static builtin_info_t builtins[] = {
    {"print", BUILTIN_PRINT, 1, AST_BUILTIN_UNIT},
    {"readLine", BUILTIN_READ_LINE, 0, AST_BUILTIN_STRING},
    {"readInt", BUILTIN_READ_INT, 0, AST_BUILTIN_INT},
    {"readDouble", BUILTIN_READ_DOUBLE, 0, AST_BUILTIN_DOUBLE},
    {"toStr", BUILTIN_TO_STR, 1, AST_BUILTIN_STRING},
    {"toInt", BUILTIN_TO_INT, 1, AST_BUILTIN_INT},
    {"strLength", BUILTIN_STR_LENGTH, 1, AST_BUILTIN_INT},
    {"chr", BUILTIN_CHR, 1, AST_BUILTIN_STRING},
    {"subStr", BUILTIN_SUB_STR, 3, AST_BUILTIN_STRING},
    {"ord", BUILTIN_ORD, 2, AST_BUILTIN_INT},
    {"readBoolean", BUILTIN_READ_BOOLEAN, 0, AST_BUILTIN_BOOLEAN},
};

// dekleracia funkcii ---------------------------------------------------
// Tabuľka viditeľných premenných
static int add_var(generator_t *gen, char *name, int id, ast_builtin_t type);
static gen_var_t *find_var(generator_t *gen, char *name);
// Zisťovanie typov a konverzie
static ast_builtin_t type_from_node(ast_node_t *type_node);
static ast_builtin_t get_type(generator_t *gen, ast_node_t *node);
static void convert_if_needed(ast_builtin_t target, ast_builtin_t value);
static bool is_relational(ast_binop_t op);
static ast_builtin_t call_return_type(generator_t *gen, ast_node_t *call);
// Návestia
static char *func_name(generator_t *gen);
static int new_label(generator_t *gen);
// Operandy symb a ich výpis
static void print_string(char *text);
static void print_symb(symb_t *symb);
static void push_symb(symb_t *symb);
static int make_symb(generator_t *gen, ast_node_t *term, symb_t *out);
// Vstavané funkcie
static builtin_info_t *find_builtin(char *name);
static void gen_print(ast_builtin_t type);
static void gen_read(generator_t *gen, char *read_type, char *default_value);
static int gen_to_str(generator_t *gen, ast_builtin_t type);
static void gen_bool_to_str(generator_t *gen);
static void gen_to_int(ast_builtin_t type);
static void gen_str_length(void);
static void gen_chr(void);
static void gen_sub_str(generator_t *gen);
static void gen_ord(generator_t *gen);
static int gen_builtin(generator_t *gen, builtin_info_t *builtin, ast_node_array_t *args);
// Volanie funkcii
static size_t item_count(ast_node_array_t *lists);
static ast_node_t *item_at(ast_node_array_t *lists, size_t index);
static char *call_name(ast_node_t *call);
static int gen_call(generator_t *gen, ast_node_t *call);
static ast_node_t *find_function(generator_t *gen, char *name);
static ast_node_t *find_function_without_lists(generator_t *gen, ast_node_t *node);
static int gen_user_call(generator_t *gen, ast_node_t *func, ast_node_array_t *arg_lists);
// Výrazy
static int gen_expr(generator_t *gen, ast_node_t *expr);
static int gen_expr_stmt(generator_t *gen, ast_node_t *expr, bool keep_result);
static int gen_unop(generator_t *gen, ast_node_t *expr);
static int gen_binop(generator_t *gen, ast_node_t *expr);
static int gen_logical(generator_t *gen, ast_node_t *expr);
// Prikazy a bloky
static int gen_var_def(generator_t *gen, ast_node_t *stmt);
static int gen_assign(generator_t *gen, ast_node_t *stmt);
static int gen_statement(generator_t *gen, ast_node_t *stmt, bool keep_result);
static int gen_return(generator_t *gen, ast_node_t *stmt);
static int gen_if(generator_t *gen, ast_node_t *stmt);
static int gen_while(generator_t *gen, ast_node_t *stmt);
static int gen_block(generator_t *gen, ast_node_t *block, bool keep_result);
// Funkcie a program
static void declare_locals(generator_t *gen, ast_node_t *node);
static int gen_function(generator_t *gen, ast_node_t *func);

// -----------------------------------------------------------------------
// Tabuľka viditeľných premenných
// -----------------------------------------------------------------------

/**
 * @brief Pridá premennú na vrchol zasobníku viditeľných premenných.
 *
 * Keď je pole plné, zdvojnásobí jeho veľkosť (prázdne pole začína na 16).
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param name Meno premennej (vypožičané z AST, neuvoľňuje sa).
 * @param id Číslo definície premennej.
 * @param type Typ premennej.
 * @return ERR_OK, alebo ERR_INTERNAL pri zlyhaní realloc.
 */
static int add_var(generator_t *gen, char *name, int id, ast_builtin_t type)
{
    if (gen->var_count == gen->var_capacity)
    {
        size_t new_capacity;
        if (gen->var_capacity == 0)
        {
            new_capacity = 16;
        }
        else
        {
            new_capacity = gen->var_capacity * 2;
        }

        gen_var_t *new_vars = realloc(gen->vars, new_capacity * sizeof(gen_var_t));
        if (new_vars == NULL)
            return ERR_INTERNAL;

        gen->vars = new_vars;
        gen->var_capacity = new_capacity;
    }

    gen->vars[gen->var_count].name = name;
    gen->vars[gen->var_count].id = id;
    gen->vars[gen->var_count].type = type;
    gen->var_count++;
    return ERR_OK;
}

/**
 * @brief Nájde viditeľnú premennú podľa mena.
 *
 * Hľadá od vrcholu zásobníku, takže nájde najvnútornejšiu definíciu.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param name Meno hľadanej premennej.
 * @return Ukazovateľ na záznam, alebo NULL, pokiaľ premenná nie je viditeľná.
 */
static gen_var_t *find_var(generator_t *gen, char *name)
{
    for (size_t i = (gen->var_count); i > 0; i--)
    {
        if (strcmp(gen->vars[i - 1].name, name) == 0)
            return &gen->vars[i - 1];
    }
    return NULL;
}

// -----------------------------------------------------------------------
// Zisťovanie typov a konverzie
// -----------------------------------------------------------------------

/**
 * @brief Vráti vstavaný typ z typového uzla AST_TYPE_NAMED.
 * @param type_node Typový uzol, môže byť NULL (typ nebol uvedený).
 * @return Typ, alebo AST_BUILTIN_NONE, pokiaľ typ nebol uvedený.
 */
static ast_builtin_t type_from_node(ast_node_t *type_node)
{
    if (type_node == NULL || type_node->kind != AST_TYPE_NAMED)
        return AST_BUILTIN_NONE;
    return type_node->type_named.builtin;
}

/**
 * @brief Zistí typ výrazu.
 *
 * Najskôr použije data_type.
 * Pokiaľ by chýbala, odvodí typ z druhu uzla.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param node Ukazovateľ na uzol AST, ktorého typ zisťujeme.
 * @return Typ výrazu, alebo AST_BUILTIN_NONE, pokiaľ ho nemožno zistiť.
 */
static ast_builtin_t get_type(generator_t *gen, ast_node_t *node)
{
    gen_var_t *var;
    ast_builtin_t left;
    ast_node_t *function;
    ast_builtin_t right;
    if (node->data_type != NULL && node->data_type->kind == AST_TYPE_NAMED)
        return node->data_type->type_named.builtin;

    switch (node->kind)
    {
    case AST_INT_LIT:
        return AST_BUILTIN_INT;
    case AST_DOUBLE_LIT:
        return AST_BUILTIN_DOUBLE;
    case AST_STR_LIT:
        return AST_BUILTIN_STRING;
    case AST_UNIT_LIT:
        return AST_BUILTIN_UNIT;
    case AST_BOOL_LIT:
        return AST_BUILTIN_BOOLEAN;
    case AST_ID:
        function = find_function_without_lists(gen, node);
        if (function != NULL)
            return type_from_node(function->func_def.return_type);
        var = find_var(gen, node->id.name);
        if (var == NULL)
            return AST_BUILTIN_NONE;
        return var->type;
    case AST_UNOP: // typ nemení, iba sa aplikuje na operand
        return get_type(gen, node->unop.operand);
    case AST_BINOP: // ak jeden double, tak výsledok double
        if (is_relational(node->binop.binop_operator))
            return AST_BUILTIN_BOOLEAN;
        if (node->binop.binop_operator == AST_OP_AND || node->binop.binop_operator == AST_OP_OR)
            return AST_BUILTIN_BOOLEAN;
        left = get_type(gen, node->binop.left_operand);
        right = get_type(gen, node->binop.right_operand);
        if (left == AST_BUILTIN_DOUBLE || right == AST_BUILTIN_DOUBLE)
            return AST_BUILTIN_DOUBLE;
        return left;
    case AST_CALL:
        return call_return_type(gen, node);
    default:
        return AST_BUILTIN_NONE;
    }
}

/**
 * @brief Vypíše inštrukciu INT2FLOATS, pokiaľ je hodnota typu Int a na jej
 *        mieste sa očakáva Double (1.3).
 * @param target Typ, ktorý sa očakáva.
 * @param value Typ hodnoty na vrchole dátového zásobníka.
 */
static void convert_if_needed(ast_builtin_t target, ast_builtin_t value)
{
    if (target == AST_BUILTIN_DOUBLE && value == AST_BUILTIN_INT)
        printf("INT2FLOATS\n");
}

/**
 * @brief Zistí, či je binárny operátor relačný (výsledok Boolean).
 * @param op Binárny operátor.
 * @return true pre <, <=, >, >=, == a !=, inak false.
 */
static bool is_relational(ast_binop_t op)
{
    return op == AST_OP_LT || op == AST_OP_LE || op == AST_OP_GT || op == AST_OP_GE ||
           op == AST_OP_EQ || op == AST_OP_NEQ;
}

/**
 * @brief Vráti návratový typ volanej funkcie.
 *
 * Vstavaná -> typ v builtins.
 * Užívateľská funkcia -> typ v hlavičke funkcie.
 * Ak užívateľská funkcia návratový typ nemá, vráti AST_BUILTIN_NONE.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param call Uzol AST_CALL.
 * @return Návratový typ, alebo AST_BUILTIN_NONE, ak ho nemožno zistiť.
 */
static ast_builtin_t call_return_type(generator_t *gen, ast_node_t *call)
{
    char *name = call_name(call);
    if (name == NULL)
        return AST_BUILTIN_NONE;

    builtin_info_t *builtin = find_builtin(name);
    if (builtin != NULL)
        return builtin->return_type;

    ast_node_t *function = find_function(gen, name);
    if (function != NULL)
        return type_from_node(function->func_def.return_type);
    return AST_BUILTIN_NONE;
}

// -----------------------------------------------------------------------
// Návestia
// -----------------------------------------------------------------------

/**
 * @brief Vráti meno práve generovanej funkcie.
 *
 * Používa sa v menách návestí, aby bolo vidieť
 * do ktorej funkcie patrí.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @return Meno funkcie.
 */
static char *func_name(generator_t *gen)
{
    return gen->current_func->func_def.func_name->id.name;
}

/**
 * @brief Vráti nové číslo pre unikátne návestie.
 *
 * If, while a vstavané funkcie si na začiatku vezmú
 * jedno číslo a použije ho vo všetkých svojich návestiach.
 * Počítadlo sa nenuluje, takže dve návestia nemôžu mať rovnaké meno
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @return Číslo návestia.
 */
static int new_label(generator_t *gen)
{
    int label = gen->next_label_id;
    gen->next_label_id++;
    return label;
}

// -----------------------------------------------------------------------
// Operandy symb a ich výpis
// -----------------------------------------------------------------------

/**
 * @brief Vypíše reťazec v tvare pre konštantu string@ (7.3).
 * @param text Ukazovateľ na reťazec, ktorý sa má formátovať a vypísať.
 *
 * Znaky s kódom 0–32, 35 (#) a 92 (\) sa zapíšu ako \xyz, kde xyz je
 * trojmiestny desiatkový kód znaku. Ostatné znaky sa vypíšu bez zmeny.
 */
static void print_string(char *text)
{
    for (size_t i = 0; text[i] != '\0'; i++)
    {
        unsigned char c = (unsigned char)text[i];
        if (c <= 32 || c == 35 || c == 92)
            printf("\\%03d", c);
        else
            putchar(c);
    }
}

/**
 * @brief Vypíše operand symb (bez konca riadku).
 * @param symb Ukazovateľ na operand, ktorý sa má vypísať.
 */
static void print_symb(symb_t *symb)
{
    switch (symb->kind)
    {
    case SYMB_INT:
        printf("int@%lld", (long long)symb->value.int_value);
        break;
    case SYMB_FLOAT:
        printf("float@%a", symb->value.float_value);
        break;
    case SYMB_STRING:
        printf("string@");
        print_string(symb->value.string_value);
        break;
    case SYMB_BOOL:
        if (symb->value.bool_value)
            printf("bool@true");
        else
            printf("bool@false");
        break;
    case SYMB_NIL:
        printf("nil@nil");
        break;
    case SYMB_VAR:
        printf("LF@%s$%d", symb->value.var.name, symb->value.var.id);
        break;
    }
}

/**
 * @brief Vypíše inštrukciu PUSHS s daným operandom.
 * @param symb Ukazovateľ na operand, ktorý sa má uložiť na dátový zásobník.
 */
static void push_symb(symb_t *symb)
{
    printf("PUSHS ");
    print_symb(symb);
    printf("\n");
}

/**
 * @brief Prevedie term (literál / identifikátor) na operand symb.
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param term Uzol AST, ktorý musí byť literál.
 * @param out Výstup: vyplnený operand.
 * @return ERR_OK, alebo ERR_INTERNAL, pokiaľ uzol nie je literál / identifikátor.
 */
static int make_symb(generator_t *gen, ast_node_t *term, symb_t *out)
{
    gen_var_t *var;
    switch (term->kind)
    {
    case AST_INT_LIT:
        out->kind = SYMB_INT;
        out->value.int_value = term->lit_int.int_num;
        break;
    case AST_DOUBLE_LIT:
        out->kind = SYMB_FLOAT;
        out->value.float_value = term->lit_double.double_num;
        break;
    case AST_STR_LIT:
        out->kind = SYMB_STRING;
        out->value.string_value = term->lit_string.string_value;
        break;
    case AST_BOOL_LIT:
        out->kind = SYMB_BOOL;
        out->value.bool_value = term->lit_bool.bool_value;
        break;
    case AST_UNIT_LIT:
        out->kind = SYMB_NIL;
        break;
    case AST_ID:
        var = find_var(gen, term->id.name);
        if (var == NULL)
            return ERR_INTERNAL;
        out->kind = SYMB_VAR;
        out->value.var.name = var->name;
        out->value.var.id = var->id;
        break;
    default:
        return ERR_INTERNAL;
    }
    return ERR_OK;
}

// -----------------------------------------------------------------------
// Vstavané funkcie
// -----------------------------------------------------------------------

/**
 * @brief Nájde vstavanú funkciu podľa mena.
 * @param name Názov hľadanej vstavanej funkcie.
 * @return Ukazovateľ na popis funkcie, alebo NULL, pokiaľ to nie je vstavaná funkcia.
 */
static builtin_info_t *find_builtin(char *name)
{
    size_t builtin_count = sizeof(builtins) / sizeof(builtins[0]);
    for (size_t i = 0; i < builtin_count; i++)
    {
        if (strcmp(builtins[i].name, name) == 0)
            return &builtins[i];
    }
    return NULL;
}

/**
 * @brief print(value): Unit
 *
 * Hodnota argumentu je na vrchole dátového zásobníka. Vyberie sa do
 * GF@$tmp1 a vypíše inštrukciou WRITE. Hodnota () sa vypíše ako "()".
 *
 * @param type Typ argumentu.
 */
static void gen_print(ast_builtin_t type)
{
    printf("POPS GF@$tmp1\n");
    if (type == AST_BUILTIN_UNIT)
    {
        printf("WRITE string@()\n");
    }
    else
    {
        printf("WRITE GF@$tmp1\n");
    }
    printf("PUSHS nil@nil\n");
}

/**
 * @brief readLine(): String, readInt(): Int, readDouble(): Double (4).
 * readBoolean(): Boolean (5.2).
 *
 * Číta riadok vstupu inštrukciou READ.
 * Ak je vstup chybný alebo už skončil (EOF), READ vráti nil, ale
 * vstavané funkcie majú vrátiť prázdny reťazec, 0, resp. false, preto sa nil
 * nahradí predvolenou hodnotou.
 *
 * Vygenerovaný kód (napr. readInt):
 *   READ GF@$tmp1 int
 *   JUMPIFNEQ $f$read$N GF@$tmp1 nil@nil    podarilo (nie je nil) jump
 *   MOVE GF@$tmp1 int@0                     chyba / EOF -> 0
 *   LABEL $f$read$N
 *   PUSHS GF@$tmp1                          výsledok na zásobník
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param read_type Typ pre inštrukciu READ: "string", "int", "float" alebo "bool".
 * @param default_value Konštanta, ktorá nahradí nil (napr. "int@0").
 */
static void gen_read(generator_t *gen, char *read_type, char *default_value)
{
    int label = new_label(gen);
    char *name = func_name(gen);

    printf("READ GF@$tmp1 %s\n", read_type);
    // ak sa podarilo (nie je nil), preskoč náhradu
    printf("JUMPIFNEQ $%s$read$%d GF@$tmp1 nil@nil\n", name, label);
    // chybný vstup alebo EOF: predvolená hodnota
    printf("MOVE GF@$tmp1 %s\n", default_value);
    printf("LABEL $%s$read$%d\n", name, label);
    // výsledok na zásobník, rovnako ako pri ostatných volaniach
    printf("PUSHS GF@$tmp1\n");
}

/**
 * @brief toStr(value): String.
 *
 * Hodnota argumentu je na vrchole dátového zásobníka.
 * Prevod závisí od typu hodnoty:
 *  Int    -> INT2STRS
 *  Double -> FLOAT2STRS
 *  String -> bez zmeny
 *  Unit   -> zahodi a pushne "()"
 *  Boolean -> "true" alebo "false"
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param type Typ argumentu.
 * @return ERR_OK, alebo ERR_INTERNAL pri neznámom type.
 */
static int gen_to_str(generator_t *gen, ast_builtin_t type)
{
    switch (type)
    {
    case AST_BUILTIN_INT:
        printf("INT2STRS\n");
        break;
    case AST_BUILTIN_DOUBLE:
        printf("FLOAT2STRS\n");
        break;
    case AST_BUILTIN_STRING:
        break;
    case AST_BUILTIN_UNIT:
        printf("POPS GF@$tmp1\n");
        printf("PUSHS string@()\n");
        break;
    case AST_BUILTIN_BOOLEAN:
        gen_bool_to_str(gen);
        break;
    default:
        return ERR_INTERNAL;
    }
    return ERR_OK;
}

/**
 * @brief toStr pre hodnotu typu Boolean (5.2).
 *
 * Hodnota sa porovná s true a podľa výsledku sa pushne reťazec "true" alebo "false".
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 */
static void gen_bool_to_str(generator_t *gen)
{
    int label = new_label(gen);
    char *name = func_name(gen);

    printf("PUSHS bool@true\n");
    printf("JUMPIFEQS $%s$tostr$%d$true\n", name, label);
    printf("PUSHS string@false\n");
    printf("JUMP $%s$tostr$%d$end\n", name, label);
    printf("LABEL $%s$tostr$%d$true\n", name, label);
    printf("PUSHS string@true\n");
    printf("LABEL $%s$tostr$%d$end\n", name, label);
}

/**
 * @brief toInt(value: Double): Int.
 *
 * Hodnota argumentu je na vrchole dátového zásobníka.
 * Desatinná časť sa oreže.
 *
 * @param type Typ argumentu.
 */
static void gen_to_int(ast_builtin_t type)
{
    if (type == AST_BUILTIN_DOUBLE)
        printf("FLOAT2INTS\n");
}

/**
 * @brief strLength(value: String): Int.
 *
 * Inštrukcia STRLEN nemá zásobníkovú verziu, reťazec sa vyberie
 * zo zásobníka do GF@$tmp1, dĺžka sa uloží tiež do GF@$tmp1
 * a odtiaľ späť na zásobník.
 */
static void gen_str_length(void)
{
    printf("POPS GF@$tmp1\n");
    printf("STRLEN GF@$tmp1 GF@$tmp1\n");
    printf("PUSHS GF@$tmp1\n");
}

/**
 * @brief chr(code: Int): String.
 *
 * Hodnota argumentu je na vrchole dátového zásobníka.
 * Kód 0-127 prevedie na jednoznakový reťazec.
 * Iná hodnota je behová chyba, ktorú ohlási samotná inštrukcia.
 */
static void gen_chr(void)
{
    printf("INT2CHARS\n");
}

/**
 * @brief subStr(value: String, start: Int, end: Int): String.
 *
 * Vráti znaky od indexu start po index end (ten už nie).
 * Pri start < 0, end < 0, start > end, start >= dĺžka alebo
 * end > dĺžka program skončí behovou chybou 40 (4).
 *
 * Pomocné premenné:
 *   GF@$tmp1 = reťazec, GF@$tmp2 = aktuálny index (začína na start),
 *   GF@$tmp3 = end, GF@$tmp4 = dĺžka, GF@$tmp5 = výsledok porovnania
 *   alebo jeden znak, GF@$tmp6 = výsledný reťazec.
 *
 * Argumenty sú na dátovom zásobníku v poradí value, start, end,
 * takže na vrchole je end. Preto sa vyberajú odzadu.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 */
static void gen_sub_str(generator_t *gen)
{
    int label = new_label(gen);
    char *name = func_name(gen);
    printf("POPS GF@$tmp3\n");
    printf("POPS GF@$tmp2\n");
    printf("POPS GF@$tmp1\n");
    printf("STRLEN GF@$tmp4 GF@$tmp1\n");

    // start < 0
    printf("LT GF@$tmp5 GF@$tmp2 int@0\n");
    printf("JUMPIFEQ $%s$substr$%d$error GF@$tmp5 bool@true\n", name, label);
    // end < 0
    printf("LT GF@$tmp5 GF@$tmp3 int@0\n");
    printf("JUMPIFEQ $%s$substr$%d$error GF@$tmp5 bool@true\n", name, label);
    // start > end
    printf("GT GF@$tmp5 GF@$tmp2 GF@$tmp3\n");
    printf("JUMPIFEQ $%s$substr$%d$error GF@$tmp5 bool@true\n", name, label);
    // start >= dĺžka <=> !(start < dĺžka)
    printf("LT GF@$tmp5 GF@$tmp2 GF@$tmp4\n");
    printf("JUMPIFEQ $%s$substr$%d$error GF@$tmp5 bool@false\n", name, label);
    // end > dĺžka
    printf("GT GF@$tmp5 GF@$tmp3 GF@$tmp4\n");
    printf("JUMPIFEQ $%s$substr$%d$error GF@$tmp5 bool@true\n", name, label);
    // cyklus: dokiaľ index != end, pridá
    printf("MOVE GF@$tmp6 string@\n");
    printf("LABEL $%s$substr$%d$loop\n", name, label);
    printf("JUMPIFEQ $%s$substr$%d$end GF@$tmp2 GF@$tmp3\n", name, label);
    printf("GETCHAR GF@$tmp5 GF@$tmp1 GF@$tmp2\n");
    printf("CONCAT GF@$tmp6 GF@$tmp6 GF@$tmp5\n");
    printf("ADD GF@$tmp2 GF@$tmp2 int@1\n");
    printf("JUMP $%s$substr$%d$loop\n", name, label);

    printf("LABEL $%s$substr$%d$error\n", name, label);
    printf("EXIT int@40\n");
    printf("LABEL $%s$substr$%d$end\n", name, label);
    printf("PUSHS GF@$tmp6\n");
}

/**
 * @brief ord(value: String, index: Int): Int.
 *
 * Vráti ASCII kód znaku na indexe. Pre prázdny reťazec alebo
 * index mimo rozsahu vráti -1 (4).
 *
 * Pomocné premenné:
 *   GF@$tmp1 = reťazec, GF@$tmp2 = index, GF@$tmp3 = dĺžka,
 *   GF@$tmp4 = výsledok porovnania, GF@$tmp5 = výsledok.
 *
 * Argumenty sú na dátovom zásobníku, na vrchole je index.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 */
static void gen_ord(generator_t *gen)
{
    int label = new_label(gen);
    char *name = func_name(gen);

    printf("POPS GF@$tmp2\n");
    printf("POPS GF@$tmp1\n");
    printf("MOVE GF@$tmp5 int@-1\n");
    printf("STRLEN GF@$tmp3 GF@$tmp1\n");
    // index < 0 -> vysledok -1
    printf("LT GF@$tmp4 GF@$tmp2 int@0\n");
    printf("JUMPIFEQ $%s$ord$%d GF@$tmp4 bool@true\n", name, label);
    // index >= dĺžka -> vysledok -1
    printf("LT GF@$tmp4 GF@$tmp2 GF@$tmp3\n");
    printf("JUMPIFEQ $%s$ord$%d GF@$tmp4 bool@false\n", name, label);

    printf("STRI2INT GF@$tmp5 GF@$tmp1 GF@$tmp2\n");
    printf("LABEL $%s$ord$%d\n", name, label);
    printf("PUSHS GF@$tmp5\n");
}

/**
 * @brief Vygeneruje volanie vstavanej funkcie.
 *
 * Argumenty sú výrazy (5.1). Najprv sa všetky vyhodnotia zľava
 * doprava na dátový zásobník a až potom sa vygeneruje samotná funkcia,
 * ktorá ich zo zásobníka vyberie. Vnorené volanie v argumente je tak
 * celé hotové skôr, než vonkajšia funkcia použije pomocné premenné GF@$tmp.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param builtin Popis volanej funkcie.
 * @param arg_lists Zoznamy argumentov volania, môže byť NULL
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_builtin(generator_t *gen, builtin_info_t *builtin, ast_node_array_t *arg_lists)
{
    ast_builtin_t arg_type[3]; // typy argumentov,max 3 argumenty subStr
    size_t count = item_count(arg_lists);
    int err;
    if (count != builtin->arg_count)
        return ERR_INTERNAL;

    for (size_t i = 0; i < count; i++)
    {
        ast_node_t *arg = item_at(arg_lists, i);
        err = gen_expr(gen, arg);
        if (err != ERR_OK)
            return err;
        arg_type[i] = get_type(gen, arg);
    }
    switch (builtin->id)
    {
    case BUILTIN_PRINT:
        gen_print(arg_type[0]);
        break;
    case BUILTIN_READ_LINE:
        gen_read(gen, "string", "string@");
        break;
    case BUILTIN_READ_INT:
        gen_read(gen, "int", "int@0");
        break;
    case BUILTIN_READ_DOUBLE:
        gen_read(gen, "float", "float@0x0p+0");
        break;
    case BUILTIN_TO_STR:
        return gen_to_str(gen, arg_type[0]);
    case BUILTIN_TO_INT:
        gen_to_int(arg_type[0]);
        break;
    case BUILTIN_STR_LENGTH:
        gen_str_length();
        break;
    case BUILTIN_CHR:
        gen_chr();
        break;
    case BUILTIN_SUB_STR:
        gen_sub_str(gen);
        break;
    case BUILTIN_ORD:
        gen_ord(gen);
        break;
    case BUILTIN_READ_BOOLEAN:
        gen_read(gen, "bool", "bool@false");
        break;
    }
    return ERR_OK;
}

// -----------------------------------------------------------------------
// Volanie funkcii
// -----------------------------------------------------------------------

/**
 * @brief Spočíta parametre alebo argumenty vo všetkých zoznamoch (5.10).
 *
 * Definícia funkcie aj volanie majú v AST pole zoznamov (uzly
 * AST_ARGS_PARAMS_ARRAY). Funkcia bez zátvoriek nemá žiadny zoznam.
 *
 * Generátor berie všetky zoznamy ako jeden dlhý zoznam:
 * add(a)(b)(c) == add(a, b, c).
 *
 * @param lists Pole zoznamov z uzla AST_FUNC_DEF alebo AST_CALL, môže byť NULL.
 * @return Počet prvkov vo všetkých zoznamoch spolu.
 */
static size_t item_count(ast_node_array_t *lists)
{
    size_t count = 0;
    if (lists == NULL)
        return 0;

    for (size_t i = 0; i < lists->node_count; i++)
    {
        ast_node_t *list = lists->data_items[i];
        if (list != NULL && list->kind == AST_ARGS_PARAMS_ARRAY)
            count += list->params_args_array.list_array.node_count;
    }
    return count;
}

/**
 * @brief Vráti parameter alebo argument podľa poradia cez všetky zoznamy.
 *
 * Ide zoznam po zozname, zľava doprava.
 *
 * @param lists Pole zoznamov z uzla AST_FUNC_DEF alebo AST_CALL, môže byť NULL.
 * @param index Poradie prvku od 0.
 * @return Uzol parametra alebo argumentu, alebo NULL ak index nie je.
 */
static ast_node_t *item_at(ast_node_array_t *lists, size_t index)
{
    if (lists == NULL)
        return NULL;

    for (size_t i = 0; i < lists->node_count; i++)
    {
        ast_node_t *list = lists->data_items[i];
        if (list == NULL || list->kind != AST_ARGS_PARAMS_ARRAY)
            continue;

        ast_node_array_t *items = &list->params_args_array.list_array;
        if (index < items->node_count)
            return items->data_items[index];
        // az v dalsom, preskoc
        index -= items->node_count;
    }
    return NULL;
}

/**
 * @brief Vráti meno volanej funkcie, alebo NULL, pokiaľ volaný výraz nie je
 *        identifikátor.
 * @param call Ukazovateľ na uzol AST predstavujúci volanie funkcie.
 * @return Ukazovateľ na reťazec s menom funkcie, alebo NULL.
 */
static char *call_name(ast_node_t *call)
{
    ast_node_t *called = call->call.called_expression;
    if (called == NULL || called->kind != AST_ID)
        return NULL;
    return called->id.name;
}

/**
 * @brief Vygeneruje volanie funkcie (vstavanej / užívateľskej).
 *
 * Výsledok volania zostane na vrchole dátového zásobníka.
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param call Ukazovateľ na uzol volania funkcie v AST.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_call(generator_t *gen, ast_node_t *call)
{
    char *name = call_name(call);
    if (name == NULL)
        return ERR_INTERNAL;
    ast_node_array_t *arg_lists = &call->call.args_array;
    builtin_info_t *builtin = find_builtin(name);
    if (builtin != NULL)
        return gen_builtin(gen, builtin, arg_lists);

    ast_node_t *function = find_function(gen, name);
    if (function != NULL)
        return gen_user_call(gen, function, arg_lists);
    return ERR_INTERNAL;
}

/**
 * @brief Nájde definíciu užívateľskej funkcie podľa mena.
 *
 * Prehľadá všetky definície.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param name Meno hľadanej funkcie.
 * @return Uzol AST_FUNC_DEF, alebo NULL, ak funkcia neexistuje.
 */
static ast_node_t *find_function(generator_t *gen, char *name)
{
    ast_node_array_t *body = &gen->program->program.body;

    for (size_t i = 0; i < body->node_count; i++)
    {
        ast_node_t *node = body->data_items[i];
        if (node->kind == AST_FUNC_DEF && strcmp(node->func_def.func_name->id.name, name) == 0)
            return node;
    }
    return NULL;
}

/**
 * @brief Zistí, či je identifikátor volanie funkcie bez zoznamu parametrov.
 *
 * Funkcia definovaná bez zátvoriek (def answer: Int = 42) sa volá len
 * svojím menom, v AST je to teda obyčajný AST_ID.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param node Uzol výrazu.
 * @return Definícia funkcie (AST_FUNC_DEF), alebo NULL, ak to nie je také volanie.
 */
static ast_node_t *find_function_without_lists(generator_t *gen, ast_node_t *node)
{
    if (node->kind != AST_ID)
        return NULL;
    // premenna s rovnakym menom ma prednost
    if (find_var(gen, node->id.name) != NULL)
        return NULL;

    ast_node_t *function = find_function(gen, node->id.name);
    if (function == NULL || function->func_def.params_array.node_count != 0)
        return NULL;
    return function;
}

/**
 * @brief Vygeneruje volanie užívateľskej funkcie.
 *
 * Argumenty sú výrazy (5.1) a môžu obsahovať ďalšie volania. Preto sa
 * najprv všetky vyhodnotia na dátový zásobník a až potom sa vytvorí
 * rámec TF. Keby bol CREATEFRAME prvý, vnorené volanie by si vytvorilo
 * vlastný TF a ten rozpracovaný by prepísalo.
 *
 * Vygenerovaný kód pre f(1, g(x)), kde f má parametre a a b:
 *   PUSHS int@1                    1. argumenty zľava doprava na zásobník
 *   (volanie g(x))                    výsledok g je na zásobníku
 *   CREATEFRAME                    2. až teraz nový rámec TF
 *   DEFVAR TF@b$0                  3. parametre odzadu, posledný
 *   POPS TF@b$0                       argument je na vrchu zásobníka
 *   DEFVAR TF@a$0
 *   POPS TF@a$0
 *   CALL $f                        f urobí PUSHFRAME, TF sa stane jej LF
 *   PUSHS TF@$retval               po POPFRAME je rámec f opäť v TF
 *
 * Pri viacerých zoznamoch sa všetky zoznamy berú ako jeden dlhý
 * zoznam (item_count, item_at). Volanie add(x)(y)(1) vygeneruje rovnaký
 * kód ako add(x, y, 1), argumenty sa vyhodnotia zľava doprava.
 * Funkcia bez zoznamu (answer) nemá argumenty takže zostane len CREATEFRAME a CALL.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param func Definícia volanej funkcie (AST_FUNC_DEF).
 * @param arg_lists Zoznamy argumentov volania, môže byť NULL
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_user_call(generator_t *gen, ast_node_t *func, ast_node_array_t *arg_lists)
{
    ast_node_array_t *param_lists = &func->func_def.params_array;
    size_t param_count = item_count(param_lists);
    size_t arg_count = item_count(arg_lists);

    if (param_count != arg_count)
        return ERR_INTERNAL;
    // 1. argumenty zľava doprava na zásobník
    for (size_t i = 0; i < arg_count; i++)
    {
        ast_node_t *param = item_at(param_lists, i);
        ast_node_t *arg = item_at(arg_lists, i);
        ast_builtin_t param_type = type_from_node(param->param.declared_type);
        int err = gen_expr(gen, arg);
        if (err != ERR_OK)
            return err;
        // Int argument pre param typ Double
        convert_if_needed(param_type, get_type(gen, arg));
    }
    // 2. až teraz nový rámec, vnorené volania hotové
    printf("CREATEFRAME\n");
    // 3. parametre odzadu, posledný argument je na vrchu zásobníka
    for (size_t i = arg_count; i > 0; i--)
    {
        ast_node_t *param = item_at(param_lists, i - 1);
        char *param_name = param->param.variable_name->id.name;
        printf("DEFVAR TF@%s$0\n", param_name);
        printf("POPS TF@%s$0\n", param_name);
    }
    printf("CALL $%s\n", func->func_def.func_name->id.name);
    // výsledok volania na zásobníku
    printf("PUSHS TF@$retval\n");
    return ERR_OK;
}

// -----------------------------------------------------------------------
// Výrazy
// -----------------------------------------------------------------------

/**
 * @brief Vygeneruje výraz, jeho hodnota zostane na dátovom zásobníku.
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param expr Ukazovateľ na uzol výrazu v AST.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_expr(generator_t *gen, ast_node_t *expr)
{
    symb_t symb;
    int err;

    if (expr == NULL)
        return ERR_INTERNAL;
    ast_node_t *function = find_function_without_lists(gen, expr);
    if (function != NULL)
        return gen_user_call(gen, function, NULL);

    switch (expr->kind)
    {
    case AST_INT_LIT:
    case AST_DOUBLE_LIT:
    case AST_STR_LIT:
    case AST_BOOL_LIT:
    case AST_UNIT_LIT:
    case AST_ID:
        err = make_symb(gen, expr, &symb);
        if (err != ERR_OK)
            return err;
        push_symb(&symb);
        return ERR_OK;
    case AST_CALL:
        return gen_call(gen, expr);
    case AST_UNOP:
        return gen_unop(gen, expr);
    case AST_BINOP:
        return gen_binop(gen, expr);
    default:
        return ERR_INTERNAL;
    }
}

/**
 * @brief Výraz ako samostatný riadok
 *
 * Hodnota výrazu sa bežne zahodí (POPS GF@$tmp1).
 * Ak je to posledný riadok tela funkcie, je to výsledok funkcie,
 * Uloží sa do LF@$retval.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param expr Ukazovateľ na uzol výrazu v AST.
 * @param keep_result true = ulož výsledok do LF@$retval, false = zahoď.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_expr_stmt(generator_t *gen, ast_node_t *expr, bool keep_result)
{
    int err = gen_expr(gen, expr);
    if (err != ERR_OK)
        return err;

    if (keep_result)
    {
        // výsledok funkcie do LF@$retval
        ast_builtin_t return_type = type_from_node(gen->current_func->func_def.return_type);
        convert_if_needed(return_type, get_type(gen, expr));
        printf("POPS LF@$retval\n");
        return ERR_OK;
    }
    printf("POPS GF@$tmp1\n");
    return ERR_OK;
}

/**
 * @brief Unárne operátory - , + a !
 *
 * Negácia sa počíta vynásobením -1.
 * Unárne + hodnotu nemení.
 * ! logická negácia je inštrukcia NOTS
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param expr Uzol AST_UNOP.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_unop(generator_t *gen, ast_node_t *expr)
{
    ast_node_t *operand = expr->unop.operand;

    int err = gen_expr(gen, operand);
    if (err != ERR_OK)
        return err;

    switch (expr->unop.unop_kind)
    {
    case AST_UOP_NEG:
        if (get_type(gen, operand) == AST_BUILTIN_DOUBLE)
            printf("PUSHS float@%a\n", -1.0);
        else
            printf("PUSHS int@-1\n");
        printf("MULS\n");
        break;
    case AST_UOP_PLUS:
        // hodnota sa nemení
        break;
    case AST_UOP_NOT:
        printf("NOTS\n");
        break;
    default:
        return ERR_INTERNAL;
    }
    return ERR_OK;
}

/**
 * @brief Binárne aritmetické operátory a konkatenácia.
 *
 * Ak je jeden operand Double a druhý Int, Int sa prevedie na Double.
 * Delenie dvoch Int je celočíselné (IDIVS, zaokrúhľuje k nule), inak desatinné (DIVS).
 * Operátor + nad String je konkatenácia, operandy sa presunú do GF@$tmp1 a GF@$tmp2.
 * Operátory <=, >= a != sa skladajú z opačnej relácie a NOTS
 * && a || v gen_logical, pravý operand sa nesmie vyhodnotiť vždy.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param expr Uzol AST_BINOP.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_binop(generator_t *gen, ast_node_t *expr)
{
    if (expr->binop.binop_operator == AST_OP_AND || expr->binop.binop_operator == AST_OP_OR)
        return gen_logical(gen, expr);
    ast_node_t *left = expr->binop.left_operand;
    ast_node_t *right = expr->binop.right_operand;
    ast_builtin_t left_type = get_type(gen, left);
    ast_builtin_t right_type = get_type(gen, right);
    bool use_double = (left_type == AST_BUILTIN_DOUBLE || right_type == AST_BUILTIN_DOUBLE);

    int err = gen_expr(gen, left);
    if (err != ERR_OK)
        return err;
    if (use_double)
        convert_if_needed(AST_BUILTIN_DOUBLE, left_type);

    err = gen_expr(gen, right);
    if (err != ERR_OK)
        return err;
    if (use_double)
        convert_if_needed(AST_BUILTIN_DOUBLE, right_type);

    switch (expr->binop.binop_operator)
    {
    case AST_OP_ADD:
        if (left_type == AST_BUILTIN_STRING)
        {
            printf("POPS GF@$tmp2\n");
            printf("POPS GF@$tmp1\n");
            printf("CONCAT GF@$tmp1 GF@$tmp1 GF@$tmp2\n");
            printf("PUSHS GF@$tmp1\n");
        }
        else
        {
            printf("ADDS\n");
        }
        break;
    case AST_OP_SUB:
        printf("SUBS\n");
        break;
    case AST_OP_MUL:
        printf("MULS\n");
        break;
    case AST_OP_DIV:
        if (use_double)
            printf("DIVS\n");
        else
            printf("IDIVS\n");
        break;
    case AST_OP_LT:
        // a < b
        printf("LTS\n");
        break;
    case AST_OP_LE:
        // a <= b <=> !(a > b)
        printf("GTS\n");
        printf("NOTS\n");
        break;
    case AST_OP_GT:
        // a > b
        printf("GTS\n");
        break;
    case AST_OP_GE:
        // a >= b <=> !(a < b)
        printf("LTS\n");
        printf("NOTS\n");
        break;
    case AST_OP_EQ:
        // a == b
        printf("EQS\n");
        break;
    case AST_OP_NEQ:
        // a != b <=> !(a == b)
        printf("EQS\n");
        printf("NOTS\n");
        break;
    default:
        // rozsirenie (++)
        return ERR_INTERNAL;
    }
    return ERR_OK;
}

/**
 * @brief Logické operátory && a ||.
 *
 * Pravý operand sa vyhodnotí len vtedy, keď ľavý ešte nerozhodol.
 * Pri && ľavé false (výsledok je false),
 * Pri || ľavé true (výsledok je true).
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param expr Uzol AST_BINOP s operátorom && alebo ||.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_logical(generator_t *gen, ast_node_t *expr)
{
    int label = new_label(gen);
    char *name = func_name(gen);
    char *op_name;
    char *left_value; // rozhoduje o postupe, výsledku

    if (expr->binop.binop_operator == AST_OP_AND)
    {
        op_name = "and";
        left_value = "bool@false";
    }
    else
    {
        op_name = "or";
        left_value = "bool@true";
    }

    // ľavý operand
    int err = gen_expr(gen, expr->binop.left_operand);
    if (err != ERR_OK)
        return err;
    // ľavý rozhodol, pravý skip
    printf("PUSHS %s\n", left_value);
    printf("JUMPIFEQS $%s$%s$%d$skip\n", name, op_name, label);
    // ľavý nerozhodol - pravý operand, jeho hodnota je výsledok
    err = gen_expr(gen, expr->binop.right_operand);
    if (err != ERR_OK)
        return err;
    printf("JUMP $%s$%s$%d$end\n", name, op_name, label);
    // ľavý rozhodol, jeho hodnota je výsledok
    printf("LABEL $%s$%s$%d$skip\n", name, op_name, label);
    printf("PUSHS %s\n", left_value);
    printf("LABEL $%s$%s$%d$end\n", name, op_name, label);
    return ERR_OK;
}

// -----------------------------------------------------------------------
// Prikazy a bloky
// -----------------------------------------------------------------------

/**
 * @brief Definícia premennej val / var (2.2).
 *
 * Premenná je definovaná (DEFVAR) už na začiatku funkcie (declare_locals),
 * tu sa iba naplní a pridá do tabuľky viditeľných premenných (zasobník).
 * Do tabuľky sa pridá až po vyhodnotení inicializácie.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param stmt Uzol AST_VAL_DEF alebo AST_VAR_DEF.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_var_def(generator_t *gen, ast_node_t *stmt)
{
    char *name = stmt->shared_def.variable_name->id.name;
    ast_node_t *value = stmt->shared_def.value;
    ast_builtin_t var_type;
    int id = gen->next_var_id;
    gen->next_var_id++;

    int err = gen_expr(gen, value);
    if (err != ERR_OK)
        return err;

    ast_builtin_t value_type = get_type(gen, value);
    if (stmt->shared_def.declared_type != NULL)
        var_type = type_from_node(stmt->shared_def.declared_type);
    else
        var_type = value_type;

    convert_if_needed(var_type, value_type);
    printf("POPS LF@%s$%d\n", name, id);

    return add_var(gen, name, id, var_type);
}

/**
 * @brief Priradenie do premennej id = výraz
 *
 * Premenná už existuje (DEFVAR bol na začiatku funkcie), preto sa iba
 * vyhodnotí pravá strana na dátový zásobník a presunie sa do premennej.
 * Meno premennej (LF@meno$id) sa nájde vo find_var, ktorá vráti najvnútornejšiu
 * viditeľnú definíciu, takže pri prekrytí sa priradí do správnej premennej.
 * Ak je premenná Double a hodnota Int, prevedie sa (INT2FLOATS).
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param stmt Uzol AST_ASSIGN.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_assign(generator_t *gen, ast_node_t *stmt)
{
    ast_node_t *target = stmt->assign.target;
    ast_node_t *value = stmt->assign.value;

    if (target == NULL || target->kind != AST_ID)
        return ERR_INTERNAL;

    gen_var_t *var = find_var(gen, target->id.name);
    if (var == NULL)
        return ERR_INTERNAL;
    // hodnota pravej strany na vrchol dátového zásobníka
    int err = gen_expr(gen, value);
    if (err != ERR_OK)
        return err;
    // Int -> Double, presun hodnoty do premennej
    convert_if_needed(var->type, get_type(gen, value));
    printf("POPS LF@%s$%d\n", var->name, var->id);
    return ERR_OK;
}

/**
 * @brief Vygeneruje jeden príkaz.
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param stmt Ukazovateľ na uzol príkazu v AST.
 * @param keep_result true = ak je príkaz výraz, jeho výsledok je výsledkom funkcie (viď
 * gen_expr_stmt).
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_statement(generator_t *gen, ast_node_t *stmt, bool keep_result)
{
    if (stmt == NULL)
        return ERR_INTERNAL;
    switch (stmt->kind)
    {
    case AST_EXPR_STMT:
        return gen_expr_stmt(gen, stmt->expr_stmt.expression, keep_result);
    case AST_VAL_DEF:
    case AST_VAR_DEF:
        return gen_var_def(gen, stmt);
    case AST_BLOCK:
        return gen_block(gen, stmt, keep_result);
    case AST_ASSIGN:
        return gen_assign(gen, stmt);
    case AST_IF:
        return gen_if(gen, stmt);
    case AST_WHILE:
        return gen_while(gen, stmt);
    case AST_RETURN:
        return gen_return(gen, stmt);
    default:
        return gen_expr_stmt(gen, stmt, keep_result);
    }
}

/**
 * @brief Príkaz return.
 *
 * Uloží hodnotu do LF@$retval a skočí na koniec funkcie ($f$end), kde je
 * POPFRAME a RETURN.
 *
 * - samostatný "return": funkcia vráti ().
 *
 * - typ Unit sa hodnota vypočíta, ale zahodí a vráti ().
 *
 * - "return výraz": hodnota výrazu je výsledok funkcie
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param stmt Uzol AST_RETURN.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_return(generator_t *gen, ast_node_t *stmt)
{
    ast_node_t *value = stmt->ret_node.value;
    ast_builtin_t return_type = type_from_node(gen->current_func->func_def.return_type);

    if (value == NULL)
    {
        printf("MOVE LF@$retval nil@nil\n");
    }
    else
    {
        int err = gen_expr(gen, value);
        if (err != ERR_OK)
            return err;

        if (return_type == AST_BUILTIN_UNIT)
        {
            printf("POPS GF@$tmp1\n");
            printf("MOVE LF@$retval nil@nil\n");
        }
        else
        {
            convert_if_needed(return_type, get_type(gen, value));
            printf("POPS LF@$retval\n");
        }
    }
    printf("JUMP $%s$end\n", func_name(gen));
    return ERR_OK;
}

/**
 * @brief Podmienený príkaz if-then-else (2.4).
 *
 * Vygenerovaný kód:
 *   (podmienka)                -> bool na vrchole zásobníka
 *   PUSHS bool@false
 *   JUMPIFEQS $f$if$N$else     ak je podmienka false, preskoč then
 *   (vetva then)
 *   JUMP $f$if$N$end
 *   LABEL $f$if$N$else
 *   (vetva else)
 *   LABEL $f$if$N$end
 *
 * Obe vetvy sú gen_block.
 * Vetva else môže chýbať, potom je za LABEL else hneď
 * LABEL end. Pri else if je vo vetve else ďalší uzol AST_IF, ten
 * gen_block spracuje ako jeden príkaz.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param stmt Uzol AST_IF.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_if(generator_t *gen, ast_node_t *stmt)
{
    int label = new_label(gen);
    char *name = func_name(gen);

    int err = gen_expr(gen, stmt->if_condition.condition);
    if (err != ERR_OK)
        return err;

    printf("PUSHS bool@false\n");
    printf("JUMPIFEQS $%s$if$%d$else\n", name, label);

    err = gen_block(gen, stmt->if_condition.then_branch, false);
    if (err != ERR_OK)
        return err;
    printf("JUMP $%s$if$%d$end\n", name, label);

    printf("LABEL $%s$if$%d$else\n", name, label);
    if (stmt->if_condition.else_branch != NULL)
    {
        err = gen_block(gen, stmt->if_condition.else_branch, false);
        if (err != ERR_OK)
            return err;
    }
    printf("LABEL $%s$if$%d$end\n", name, label);
    return ERR_OK;
}

/**
 * @brief Cyklus while (2.5).
 *
 * Vygenerovaný kód:
 *   LABEL $f$while$N$start         začiatok cyklu
 *   (podmienka)                    -> bool na vrchole zásobníka
 *   PUSHS bool@false
 *   JUMPIFEQS $f$while$N$end       ak je podmienka false, koniec cyklu
 *   (telo cyklu)
 *   JUMP $f$while$N$start
 *   LABEL $f$while$N$end
 *
 * Premenné z tela majú DEFVAR na začiatku funkcie
 * (declare_locals), preto sa pri opakovaní cyklu nedefinujú znova.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param stmt Uzol AST_WHILE.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_while(generator_t *gen, ast_node_t *stmt)
{
    int label = new_label(gen);
    char *name = func_name(gen);

    printf("LABEL $%s$while$%d$start\n", name, label);

    int err = gen_expr(gen, stmt->while_loop.condition);
    if (err != ERR_OK)
        return err;
    printf("PUSHS bool@false\n");
    printf("JUMPIFEQS $%s$while$%d$end\n", name, label);

    err = gen_block(gen, stmt->while_loop.body, false);
    if (err != ERR_OK)
        return err;
    printf("JUMP $%s$while$%d$start\n", name, label);

    printf("LABEL $%s$while$%d$end\n", name, label);
    return ERR_OK;
}

/**
 * @brief Vygeneruje blok príkazov.
 *
 * Ak uzol nie je AST_BLOCK ale jediný riadok, spracuje
 * sa ako blok s jediným príkazom.
 * Po skončení Bloku sa zabudnú premenné.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param block Ukazovateľ na uzol bloku v AST.
 * @param keep_result true = výsledok posledného riadku bloku je výsledkom
 *        funkcie (používa sa len pre telo funkcie).
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_block(generator_t *gen, ast_node_t *block, bool keep_result)
{
    int err = ERR_OK;
    size_t saved_count = gen->var_count;
    if (block == NULL)
        return ERR_INTERNAL;
    if (block->kind != AST_BLOCK)
    {
        err = gen_statement(gen, block, keep_result);
    }
    else
    {
        ast_node_array_t *stmts = &block->block.statements;
        for (size_t i = 0; i < stmts->node_count; i++)
        { // iba posledný riadok
            bool is_last = (i + 1 == stmts->node_count);
            err = gen_statement(gen, stmts->data_items[i], keep_result && is_last);
            if (err != ERR_OK)
                break;
        }
    }
    gen->var_count = saved_count;
    return err;
}

// -----------------------------------------------------------------------
// Funkcie a program
// -----------------------------------------------------------------------

/**
 * @brief Vypíše DEFVAR pre všetky lokálne premenné v podstrome.
 *
 * Všetky premenné funkcie sa definujú hneď na jej začiatku.
 *
 * Prechádza príkazy v rovnakom poradí ako generovanie (blok zhora nadol),
 * takže premenné dostanú rovnaké id, aké im potom pridelí gen_var_def.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param node Uzol AST, v ktorom sa hľadajú definície premenných.
 */
static void declare_locals(generator_t *gen, ast_node_t *node)
{
    if (node == NULL)
        return;
    switch (node->kind)
    {
    case AST_BLOCK:
        for (size_t i = 0; i < node->block.statements.node_count; i++)
            declare_locals(gen, node->block.statements.data_items[i]);
        break;
    case AST_VAL_DEF:
    case AST_VAR_DEF:
        printf("DEFVAR LF@%s$%d\n", node->shared_def.variable_name->id.name, gen->next_var_id);
        gen->next_var_id++;
        break;
    case AST_IF:
        declare_locals(gen, node->if_condition.then_branch);
        declare_locals(gen, node->if_condition.else_branch);
        break;
    case AST_WHILE:
        declare_locals(gen, node->while_loop.body);
        break;
    default:
        break;
    }
}

/**
 * @brief Vygeneruje jednu užívateľskú funkciu.
 *
 * Parametre vytvoril volajúci (gen_user_call) ako TF@meno$0, po PUSHFRAME
 * sú to LF@meno$0. Parametre zo všetkých zoznamov sú v jednom rámci
 * Výsledok funkcie: LF@$retval je na začiatku (). Ak je
 * posledný riadok tela výraz, jeho hodnota sa do LF@$retval uloží.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param func Ukazovateľ na uzol definície funkcie v AST.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_function(generator_t *gen, ast_node_t *func)
{
    char *name = func->func_def.func_name->id.name;
    ast_node_t *body = func->func_def.body;
    ast_builtin_t return_type = type_from_node(func->func_def.return_type);
    int err;

    if (body == NULL)
        return ERR_INTERNAL;
    gen->current_func = func;
    gen->var_count = 0;
    printf("LABEL $%s\n", name);
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@$retval\n");
    printf("MOVE LF@$retval nil@nil\n");

    // parametre už v rámci sú, iba sa zapíšu do tabuľky premenných (id 0)
    // parametre zo všetkých zoznamov, funkcia bez zoznamu nemá žiadny
    ast_node_array_t *param_lists = &func->func_def.params_array;
    size_t param_count = item_count(param_lists);
    for (size_t i = 0; i < param_count; i++)
    {
        ast_node_t *param = item_at(param_lists, i);
        err = add_var(gen, param->param.variable_name->id.name, 0,
                      type_from_node(param->param.declared_type));
        if (err != ERR_OK)
            return err;
    }

    gen->next_var_id = 1;
    declare_locals(gen, body);
    gen->next_var_id = 1;
    // pri Unit sa zahodi inak hodnota posledneho riadka
    err = gen_block(gen, body, return_type != AST_BUILTIN_UNIT);
    if (err != ERR_OK)
        return err;

    printf("LABEL $%s$end\n", name);
    printf("POPFRAME\n");
    printf("RETURN\n");
    return ERR_OK;
}

int generate_code(ast_node_t *program)
{
    generator_t gen;
    ast_node_t *main_func = NULL;
    int err = ERR_OK;
    if (program == NULL || program->kind != AST_PROGRAM)
        return ERR_INTERNAL;
    gen.program = program;
    gen.current_func = NULL;

    gen.vars = NULL;
    gen.var_count = 0;
    gen.var_capacity = 0;
    gen.next_var_id = 1;
    gen.next_label_id = 0;
    // hladanie main
    for (size_t i = 0; i < program->program.body.node_count; i++)
    {
        ast_node_t *node = program->program.body.data_items[i];
        if (node->kind == AST_FUNC_DEF && node->func_def.is_main)
            main_func = node;
    }
    if (main_func == NULL)
        return ERR_INTERNAL;
    // zaciatok programu
    printf(".IFJcode26\n");
    printf("DEFVAR GF@$tmp1\n");
    printf("DEFVAR GF@$tmp2\n");
    printf("DEFVAR GF@$tmp3\n");
    printf("DEFVAR GF@$tmp4\n");
    printf("DEFVAR GF@$tmp5\n");
    printf("DEFVAR GF@$tmp6\n");
    printf("CREATEFRAME\n");
    printf("CALL $%s\n", main_func->func_def.func_name->id.name);
    printf("EXIT int@0\n");
    // vsetky funkcie programu
    for (size_t i = 0; i < program->program.body.node_count; i++)
    {
        ast_node_t *node = program->program.body.data_items[i];
        if (node->kind == AST_FUNC_DEF)
        {
            err = gen_function(&gen, node);
            if (err != ERR_OK)
                break;
        }
    }
    free(gen.vars);
    return err;
}