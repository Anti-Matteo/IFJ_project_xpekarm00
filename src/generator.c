/**
 * @file generator.c
 * @brief Implementácia generátoru cielového kódu IFJcode26
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Patrik Čierňava [xciernp00]
 */

#include "generator.h"
#include "errors.h"
#include <stdio.h>
#include <string.h>

/** Vstavané funkcie zo špecifikácie (4). */
static builtin_info_t builtins[] = {
    {"print", BUILTIN_PRINT, 1, AST_BUILTIN_UNIT},
};

// dekleracia funkcii ---------------------------------------------------
// Pomocné funkcie
static ast_node_array_t *first_list(ast_node_array_t *lists);
static char *call_name(ast_node_t *call);
static builtin_info_t *find_builtin(char *name);
static ast_builtin_t get_type(generator_t *gen, ast_node_t *node);
// Operandy symb a ich výpis
static void print_string(char *text);
static void print_symb(symb_t *symb);
static void push_symb(symb_t *symb);
static int make_symb(generator_t *gen, ast_node_t *term, symb_t *out);
// Vstavané funkcie
static void gen_print(symb_t *value);
static int gen_builtin(generator_t *gen, builtin_info_t *builtin, ast_node_array_t *args);
// Volanie funkcii
static int gen_call(generator_t *gen, ast_node_t *call);
// Výrazy
static int gen_expr(generator_t *gen, ast_node_t *expr);
// Prikazy
static int gen_expr_stmt(generator_t *gen, ast_node_t *expr);
static int gen_statement(generator_t *gen, ast_node_t *stmt);
static int gen_block(generator_t *gen, ast_node_t *block);
static int gen_function(generator_t *gen, ast_node_t *func);

// -----------------------------------------------------------------------
// Pomocné funkcie

/**
 * @brief Vráti prvý zoznam parametrov alebo argumentov.
 *
 * Definícia funkcie aj volanie majú v AST pole zoznamov (uzly
 * AST_ARGS_PARAMS_ARRAY). V základnom zadaní je zoznam vždy práve jeden.
 *
 * @param lists Pole zoznamov z uzla AST_FUNC_DEF alebo AST_CALL.
 * @return Ukazovateľ na pole prvkov zoznamu, alebo NULL, pokiaľ zoznam chýba.
 */
static ast_node_array_t *first_list(ast_node_array_t *lists)
{
    if (lists->node_count == 0)
        return NULL;

    ast_node_t *list = lists->data_items[0];
    if (list == NULL || list->kind != AST_ARGS_PARAMS_ARRAY)
        return NULL;
    return &list->params_args_array.list_array;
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
    // gen todo
    (void)gen;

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
    default:
        return AST_BUILTIN_NONE;
        // TODO: AST_ID, AST_UNOP, AST_BINOP, AST_CALL, ...
    }
}

// -----------------------------------------------------------------------
// Operandy symb a ich výpis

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
    case SYMB_NIL:
        printf("nil@nil");
        break;
        // TODO: SYMB_VAR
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
    out->type = get_type(gen, term);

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
    case AST_UNIT_LIT:
        out->kind = SYMB_NIL;
        break;
    default:
        return ERR_INTERNAL;
        // TODO: AST_ID, ...
    }
    return ERR_OK;
}

// ------------------------------------------------------------------------
// Vstavané funkcie (4)
// Každá nechá svoj výsledok na vrchole dátového zásobníka.

/**
 * @brief print(value): Unit
 *
 * Int, Double a String vypíše inštrukciou WRITE, hodnota () sa vypíše
 * ako reťazec "()".
 * @param value Ukazovateľ na operand, ktorý sa má vytlačiť.
 */
static void gen_print(symb_t *value)
{
    if (value->type == AST_BUILTIN_UNIT)
    {
        printf("WRITE string@()\n");
    }
    else
    {
        printf("WRITE ");
        print_symb(value);
        printf("\n");
    }
    printf("PUSHS nil@nil\n");
}

/**
 * @brief Vygeneruje volanie vstavanej funkcie.
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param builtin Popis volanej funkcie.
 * @param args Argumenty volania (termy), môže byť NULL.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_builtin(generator_t *gen, builtin_info_t *builtin, ast_node_array_t *args)
{
    symb_t arg[3]; // max 3 argumenty subStr
    size_t count = 0;
    int err;

    if (args != NULL)
        count = args->node_count;
    if (count != builtin->arg_count)
        return ERR_INTERNAL;

    for (size_t i = 0; i < count; i++)
    {
        err = make_symb(gen, args->data_items[i], &arg[i]);
        if (err != ERR_OK)
            return err;
    }
    switch (builtin->id)
    {
    case BUILTIN_PRINT:
        gen_print(&arg[0]);
        break;
    }
    // TODO: ostatné vstavané funkcie
    return ERR_OK;
}

// ------------------------------------------------------------------------
// Volanie funkcii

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

    ast_node_array_t *args = first_list(&call->call.args_array);

    builtin_info_t *builtin = find_builtin(name);
    if (builtin != NULL)
        return gen_builtin(gen, builtin, args);

    // TODO: uživatelské funkcie
    return ERR_INTERNAL;
}

// ------------------------------------------------------------------------
// Výrazy (3)
// Výsledok každého výrazu zostane na vrchole dátového zásobníka.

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

    switch (expr->kind)
    {
    case AST_INT_LIT:
    case AST_DOUBLE_LIT:
    case AST_STR_LIT:
    case AST_UNIT_LIT:
        err = make_symb(gen, expr, &symb);
        if (err != ERR_OK)
            return err;
        push_symb(&symb);
        return ERR_OK;
    case AST_CALL:
        return gen_call(gen, expr);
    default:
        // TODO: unop, binop, id, ...
        return ERR_INTERNAL;
    }
}

// ------------------------------------------------------------------------
// Prikazy (2)

/**
 * @brief Výraz alebo volanie ako samostatný príkaz, hodnota sa zahodí.
 *
 * Napr. volanie funkcie, ktorej návratovú hodnotu nikde nepriradzujeme, alebo osamelý výraz.
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param expr Ukazovateľ na uzol výrazu v AST.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_expr_stmt(generator_t *gen, ast_node_t *expr)
{
    int err = gen_expr(gen, expr);
    if (err != ERR_OK)
        return err;

    printf("POPS GF@$tmp1\n");
    return ERR_OK;
}

/**
 * @brief Vygeneruje jeden príkaz.
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param stmt Ukazovateľ na uzol príkazu v AST.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_statement(generator_t *gen, ast_node_t *stmt)
{
    if (stmt == NULL)
        return ERR_INTERNAL;
    switch (stmt->kind)
    {
    case AST_EXPR_STMT:
        return gen_expr_stmt(gen, stmt->expr_stmt.expression);
    default:
        // TODO: assign, return, if, while, ...
        return gen_expr_stmt(gen, stmt);
    }
}

/**
 * @brief Vygeneruje blok príkazov.
 *
 * Ak uzol nie je AST_BLOCK ale jediný riadok, spracuje
 * sa ako blok s jediným príkazom.
 *
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param block Ukazovateľ na uzol bloku v AST.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_block(generator_t *gen, ast_node_t *block)
{
    int err = ERR_OK;

    if (block == NULL)
        return ERR_INTERNAL;
    if (block->kind != AST_BLOCK)
    {
        err = gen_statement(gen, block);
    }
    else
    {
        ast_node_array_t *stmts = &block->block.statements;
        for (size_t i = 0; i < stmts->node_count; i++)
        {
            err = gen_statement(gen, stmts->data_items[i]);
            if (err != ERR_OK)
                break;
        }
    }
    return err;
}

/**
 * @brief Vygeneruje jednu užívateľskú funkciu.
 * @param gen Ukazovateľ na aktuálny stav generátora.
 * @param func Ukazovateľ na uzol definície funkcie v AST.
 * @return ERR_OK, alebo ERR_INTERNAL.
 */
static int gen_function(generator_t *gen, ast_node_t *func)
{
    char *name = func->func_def.func_name->id.name;
    ast_node_t *body = func->func_def.body;
    int err;

    if (body == NULL)
        return ERR_INTERNAL;
    gen->current_func = func;
    printf("LABEL $%s\n", name);
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@$retval\n");
    printf("MOVE LF@$retval nil@nil\n");

    err = gen_block(gen, body);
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
    return err;
}