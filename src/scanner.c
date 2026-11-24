/**
 * @file scanner.c
 * @brief Implementace lexikálního analyzátoru
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#include "scanner.h"
#include "errors.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define DSTR_INIT_CAP 16
#define INDENT_STACK_INIT_CAP 16

typedef enum
{
    SCAN_START,
    SCAN_ID,
    SCAN_INT,
    SCAN_DOUBLE,
    SCAN_EXPONENT,
    SCAN_STRING,
    SCAN_MAIN,
} scanner_state;

void scanner_init(scanner *sc, FILE *file)
{
    sc->file = file;
    sc->paren_depth = 0;
    sc->line_count = 0;
    sc->dedent_count = 0;
    sc->at_line_start = true;
    sc->indent_cap = INDENT_STACK_INIT_CAP;

    sc->indent_stack = malloc(sc->indent_cap * sizeof(int));
    if (sc->indent_stack != NULL)
    {
        sc->indent_stack[0] = 0;
    }
    sc->indent_top = 0;
    sc->seen_newline = false;
    sc->seen_newline_in_parens = false;
}

void scanner_destroy(scanner *sc)
{
    sc->file = NULL;
    sc->paren_depth = 0;
    sc->line_count = 0;
    sc->dedent_count = 0;
    free(sc->indent_stack);
    sc->indent_stack = NULL;
    sc->indent_top = 0;
    sc->indent_cap = 0;
    sc->seen_newline = false;
    sc->seen_newline_in_parens = false;
}

static bool indent_push(scanner *sc, int indent)
{
    if (sc->indent_top + 1 >= sc->indent_cap)
    {
        int new_cap = sc->indent_cap * 2;
        int *tmp = realloc(sc->indent_stack, new_cap * sizeof(int));
        if (tmp == NULL)
        {
            return false;
        }
        sc->indent_stack = tmp;
        sc->indent_cap = new_cap;
    }

    sc->indent_top++;
    sc->indent_stack[sc->indent_top] = indent;
    return true;
}

/**
 * @brief Zkontroluje token a aktualizuje stav scanneru.
 * @param sc Ukazatel na scanner.
 * @param tok Ukazatel na token.
 * @return ERR_OK při úspěchu, jinak chybový kód.
 */
static int check_token(scanner *sc, token *tok)
{
    if (sc->paren_depth > 0)
    {
        tok->had_newline = sc->seen_newline_in_parens;
    }
    else
    {
        tok->had_newline = sc->seen_newline;
    }

    if (tok->type == TOK_LPAR)
    {
        sc->paren_depth++;
        sc->seen_newline_in_parens = false;
    }
    else if (tok->type == TOK_RPAR)
    {
        if (sc->paren_depth > 0)
        {
            sc->paren_depth--;
        }
    }
    else if (sc->paren_depth > 0)
    {
        sc->seen_newline_in_parens = false;
    }

    if (tok->type != TOK_INDENT && tok->type != TOK_DEDENT)
    {
        sc->seen_newline = false;
    }
    return ERR_OK;
}

/**
 * @brief Přeskočí komentář ve vstupním souboru. Může měnit počet řádků a stav ve scanneru.
 * @param sc Ukazatel na scanner.
 * @param is_block True, pokud se jedná o blokový komentář, jinak false.
 * @return ERR_OK při úspěchu, jinak chybový kód.
 */
static int skip_comment(scanner *sc, bool is_block)
{
    FILE *file = sc->file;
    int c;

    if (!is_block)
    {
        while (true)
        {
            c = fgetc(file);

            if (c == '\n')
            {
                sc->line_count++;

                if (sc->paren_depth > 0)
                {
                    sc->seen_newline_in_parens = true;
                }
                else
                {
                    sc->seen_newline = true;
                }

                sc->at_line_start = true;
                break;
            }
            else if (c == EOF)
            {
                break;
            }
        }
        return ERR_OK;
    }
    else
    {
        int previous = 0;
        int nested_comm_count = 1;
        int tmp_line_count = sc->line_count;
        int start_line_count = sc->line_count;

        while (true)
        {
            c = fgetc(file);
            if (c == EOF)
            {
                return ERR_LEXICAL;
            }
            if (c == '\n')
            {
                tmp_line_count++;
                if (sc->paren_depth > 0)
                {
                    sc->seen_newline_in_parens = true;
                }
                else
                {
                    sc->seen_newline = true;
                }
            }
            if (c == '*' && previous == '/')
            {
                nested_comm_count++;
                previous = 0;
            }
            if (previous == '*' && c == '/')
            {
                nested_comm_count--;
                previous = 0;
                if (nested_comm_count == 0)
                {
                    sc->line_count = tmp_line_count;

                    if (start_line_count < tmp_line_count)
                    {
                        while (true)
                        {
                            c = fgetc(file);
                            if (c == '\n')
                            {
                                sc->line_count++;
                                sc->at_line_start = true;
                                break;
                            }
                            else if (c == EOF)
                            {
                                break;
                            }
                            else if (c == ' ' || c == '\t' || c == '\r')
                            {
                                continue;
                            }
                            else if (c == '/')
                            {
                                int peek = fgetc(file);
                                if (peek == '/')
                                {
                                    int result = skip_comment(sc, false);
                                    if (result != ERR_OK)
                                    {
                                        return result;
                                    }
                                    break;
                                }
                                else if (peek == '*')
                                {
                                    int result = skip_comment(sc, true);
                                    if (result != ERR_OK)
                                    {
                                        return result;
                                    }
                                    break;
                                }
                                else
                                {
                                    return ERR_LEXICAL;
                                }
                            }
                            else
                            {
                                return ERR_LEXICAL;
                            }
                        }
                    }
                    break;
                }
            }
            previous = c;
        }
        return ERR_OK;
    }
}

int get_next_token(scanner *sc, token *tok)
{
    if (sc->indent_stack == NULL)
    {
        return ERR_INTERNAL;
    }

    if (sc->dedent_count > 0)
    {
        sc->dedent_count--;
        tok->type = TOK_DEDENT;
        tok->line = sc->line_count + 1;
        return check_token(sc, tok);
    }

    FILE *file = sc->file;

    scanner_state state = SCAN_START;
    int c;
    bool line_string = true;
    bool has_exponent = false;
    int tmp_line_count = sc->line_count;

    dstring str_buffer;
    if (!dstr_init(&str_buffer))
    {
        return ERR_INTERNAL;
    }

    while (true)
    {
        if (sc->at_line_start && state == SCAN_START)
        {
            int spaces = 0;
            bool has_tab = false;
            while (true)
            {
                c = fgetc(file);
                if (c == ' ')
                {
                    spaces++;
                }
                else if (c == '\t')
                {
                    has_tab = true;
                }
                else if (c == '\r')
                {
                    continue;
                }
                else if (c == '/')
                {
                    int peek = fgetc(file);
                    if (peek == '/')
                    {
                        skip_comment(sc, false);
                        spaces = 0;
                        has_tab = false;
                        continue;
                    }
                    else if (peek == '*')
                    {
                        int start_lc = sc->line_count;
                        int result = skip_comment(sc, true);
                        if (result != ERR_OK)
                        {
                            dstr_free(&str_buffer);
                            return result;
                        }

                        if (sc->line_count > start_lc)
                        {
                            spaces = 0;
                            has_tab = false;
                        }
                        continue;
                    }
                    else
                    {
                        ungetc(peek, file);
                        break;
                    }
                }
                else
                {
                    break;
                }
            }

            if (c == '\n')
            {
                sc->line_count++;
                sc->at_line_start = true;
                if (sc->paren_depth > 0)
                {
                    sc->seen_newline_in_parens = true;
                }
                else
                {
                    sc->seen_newline = true;
                }
                continue;
            }

            if (c == EOF)
            {
                dstr_free(&str_buffer);
                if (sc->indent_top > 0)
                {
                    sc->dedent_count = sc->indent_top - 1;
                    sc->indent_top = 0;
                    tok->type = TOK_DEDENT;
                    tok->line = sc->line_count + 1;
                    return check_token(sc, tok);
                }
                else
                {
                    tok->type = TOK_EOF;
                    tok->line = sc->line_count + 1;
                    return check_token(sc, tok);
                }
            }

            if (has_tab)
            {
                dstr_free(&str_buffer);
                return ERR_LEXICAL;
            }

            sc->at_line_start = false;
            ungetc(c, file);
            int current_indent = sc->indent_stack[sc->indent_top];

            if (sc->paren_depth > 0)
            {
                if (spaces <= current_indent && c != ')')
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
            }
            else
            {
                if (spaces > current_indent)
                {
                    if (!indent_push(sc, spaces))
                    {
                        dstr_free(&str_buffer);
                        return ERR_INTERNAL;
                    }
                    tok->type = TOK_INDENT;
                    tok->line = sc->line_count + 1;
                    dstr_free(&str_buffer);
                    return check_token(sc, tok);
                }
                else if (spaces == current_indent)
                {
                    // pokračovat ve skenování
                }
                else
                {
                    while (sc->indent_top > 0 && spaces < sc->indent_stack[sc->indent_top])
                    {
                        sc->dedent_count++;
                        sc->indent_top--;
                    }

                    if (spaces != sc->indent_stack[sc->indent_top])
                    {
                        dstr_free(&str_buffer);
                        return ERR_LEXICAL;
                    }

                    tok->type = TOK_DEDENT;
                    tok->line = sc->line_count + 1;
                    sc->dedent_count--;
                    dstr_free(&str_buffer);
                    return check_token(sc, tok);
                }
            }
        }

        c = fgetc(file);
        tok->line =
            sc->line_count + 1; // line_count je indexován od 0, ale řádky jsou číslovány od 1

        switch (state)
        {
        case SCAN_START:
            if (isalpha(c) || c == '_')
            {
                int peek = fgetc(file);
                if (c == '_' && (!isalnum(peek) && peek != '_'))
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
                ungetc(peek, file);

                state = SCAN_ID;
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
            }
            else if (isdigit(c))
            {
                state = SCAN_INT;
                if (c == '0') // pokud je první znak nula, následující znak nesmí být číslo
                {
                    int peek = fgetc(file);
                    if (isdigit(peek) || peek == '_')
                    {
                        dstr_free(&str_buffer);
                        return ERR_LEXICAL;
                    }
                    else
                    {
                        ungetc(peek, file);
                    }
                }

                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
            }
            else if (c == '.')
            {
                state = SCAN_DOUBLE;
                int peek = fgetc(file);
                if (!isdigit(peek))
                {
                    tok->type = TOK_PERIOD;
                    dstr_free(&str_buffer);
                    ungetc(peek, file);
                    return check_token(sc, tok);
                }
                else
                {
                    ungetc(peek, file);
                }

                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
            }
            else if (c == '+')
            {
                tok->type = TOK_PLUS;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == '-')
            {
                tok->type = TOK_MINUS;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == '*')
            {
                tok->type = TOK_STAR;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == EOF)
            {
                dstr_free(&str_buffer);
                if (sc->indent_top > 0)
                {
                    sc->dedent_count = sc->indent_top - 1;
                    sc->indent_top = 0;
                    tok->type = TOK_DEDENT;
                    tok->line = sc->line_count + 1;
                    return check_token(sc, tok);
                }
                else
                {
                    tok->type = TOK_EOF;
                    tok->line = sc->line_count + 1;
                    return check_token(sc, tok);
                }
            }
            else if (c == '=')
            {
                int peek = fgetc(file);
                if (peek == '=')
                {
                    tok->type = TOK_EQ;
                    dstr_free(&str_buffer);
                    return check_token(sc, tok);
                }
                else
                {
                    ungetc(peek, file);
                }
                tok->type = TOK_ASSIGN;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == '!')
            {
                int peek = fgetc(file);
                if (peek == '=')
                {
                    tok->type = TOK_NEQ;
                    dstr_free(&str_buffer);
                    return check_token(sc, tok);
                }
                else
                {
                    ungetc(peek, file);
                    tok->type = TOK_NOT;
                    dstr_free(&str_buffer);
                    return check_token(sc, tok);
                }
            }
            else if (c == '&')
            {
                int peek = fgetc(file);
                if (peek == '&')
                {
                    tok->type = TOK_AND;
                    dstr_free(&str_buffer);
                    return check_token(sc, tok);
                }
                else
                {
                    ungetc(peek, file);
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
            }
            else if (c == '|')
            {
                int peek = fgetc(file);
                if (peek == '|')
                {
                    tok->type = TOK_OR;
                    dstr_free(&str_buffer);
                    return check_token(sc, tok);
                }
                else
                {
                    ungetc(peek, file);
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
            }
            else if (c == '>')
            {
                int peek = fgetc(file);
                if (peek == '=')
                {
                    tok->type = TOK_GE;
                    dstr_free(&str_buffer);

                    return check_token(sc, tok);
                }
                else
                {
                    ungetc(peek, file);
                }
                tok->type = TOK_GT;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == '<')
            {
                int peek = fgetc(file);
                if (peek == '=')
                {
                    tok->type = TOK_LE;
                    dstr_free(&str_buffer);

                    return check_token(sc, tok);
                }
                else
                {
                    ungetc(peek, file);
                }
                tok->type = TOK_LT;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == '\n')
            {
                sc->line_count++;
                sc->at_line_start = true;
                if (sc->paren_depth > 0)
                {
                    sc->seen_newline_in_parens = true;
                }
                else
                {
                    sc->seen_newline = true;
                }
            }
            else if (c == '"')
            {
                state = SCAN_STRING;
                tmp_line_count = sc->line_count;

                int peek = fgetc(file);
                if (peek == '"')
                {
                    peek = fgetc(file);
                    if (peek != '"')
                    {
                        tok->type = TOK_STRING;
                        tok->value.string_value = dstr_take(&str_buffer);

                        dstr_free(&str_buffer);
                        ungetc(peek, file);
                        return check_token(sc, tok);
                    }
                    line_string = false;
                }
                else
                {
                    ungetc(peek, file);
                }
            }
            else if (c == '(')
            {
                tok->type = TOK_LPAR;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == ')')
            {
                tok->type = TOK_RPAR;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == ',')
            {
                tok->type = TOK_COMMA;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == ';')
            {
                tok->type = TOK_SEMI;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == ':')
            {
                tok->type = TOK_COLON;
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            else if (c == '/')
            {
                int peek = fgetc(file);
                if (peek == '/')
                {
                    skip_comment(sc, false);
                    continue;
                }
                else if (peek == '*')
                {
                    int result = skip_comment(sc, true);
                    if (result != ERR_OK)
                    {
                        dstr_free(&str_buffer);
                        return result;
                    }
                    continue;
                }
                else
                {
                    ungetc(peek, file);
                    tok->type = TOK_SLASH;
                    dstr_free(&str_buffer);
                    return check_token(sc, tok);
                }
            }
            else if (c == '@')
            {
                state = SCAN_MAIN;
                c = fgetc(file);
                if (isspace(c) || c == EOF)
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
                ungetc(c, file);
            }
            else if (c == ' ' || c == '\t' || c == '\r')
            {
                // ignorovat mezery a tabulátory
            }
            else
            {
                dstr_free(&str_buffer);
                return ERR_LEXICAL;
            }

            break;

        case SCAN_ID:
            if (isalnum(c) || c == '_')
            {
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
            }
            else
            {
                ungetc(c, file);
                token_type type;
                if (is_keyword(str_buffer.data, &type))
                {
                    tok->type = type;
                }
                else
                {
                    if (strcmp(str_buffer.data, "true") == 0)
                    {
                        tok->type = TOK_BOOL;
                        tok->value.bool_value = true;
                    }
                    else if (strcmp(str_buffer.data, "false") == 0)
                    {
                        tok->type = TOK_BOOL;
                        tok->value.bool_value = false;
                    }
                    else
                    {
                        tok->type = TOK_ID;
                        tok->value.id_value = dstr_take(&str_buffer);
                    }
                }
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            break;

        case SCAN_INT:
            if (isdigit(c) || c == '_')
            {
                if (c == '_')
                {
                    int peek = fgetc(file);
                    if (!isdigit(peek) && peek != '_')
                    {
                        dstr_free(&str_buffer);
                        return ERR_LEXICAL;
                    }
                    ungetc(peek, file);
                }
                else
                {
                    if (!dstr_push(&str_buffer, c))
                    {
                        dstr_free(&str_buffer);
                        return ERR_INTERNAL;
                    }
                }
            }
            else if (c == '.')
            {
                int peek = fgetc(file);
                if (!isdigit(peek))
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
                else
                {
                    ungetc(peek, file);
                }

                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
                state = SCAN_DOUBLE;
            }
            else if (c == 'e' || c == 'E')
            {
                state = SCAN_EXPONENT;
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
                int peek = fgetc(file);
                if (peek != '+' && peek != '-' && !isdigit(peek))
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
                else
                {
                    ungetc(peek, file);
                }
            }
            else
            {
                ungetc(c, file);
                tok->type = TOK_INT;
                tok->value.int_value = strtol(str_buffer.data, NULL, 10);
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            break;

        case SCAN_DOUBLE:
            if (isdigit(c) || c == '_')
            {
                if (c == '_')
                {
                    int peek = fgetc(file);
                    if (!isdigit(peek) && peek != '_')
                    {
                        dstr_free(&str_buffer);
                        return ERR_LEXICAL;
                    }
                    ungetc(peek, file);
                }
                else
                {
                    if (!dstr_push(&str_buffer, c))
                    {
                        dstr_free(&str_buffer);
                        return ERR_INTERNAL;
                    }
                }
            }
            else if ((c == 'e' || c == 'E') && !has_exponent)
            {
                state = SCAN_EXPONENT;
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
                int peek = fgetc(file);
                if (peek != '+' && peek != '-' && !isdigit(peek))
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
                else
                {
                    ungetc(peek, file);
                }
            }
            else
            {
                if (c == 'd' || c == 'D')
                {
                    if (!dstr_push(&str_buffer, c))
                    {
                        dstr_free(&str_buffer);
                        return ERR_INTERNAL;
                    }
                }
                else
                {
                    ungetc(c, file);
                }
                tok->type = TOK_DOUBLE;
                tok->value.double_value = strtod(str_buffer.data, NULL);
                dstr_free(&str_buffer);

                return check_token(sc, tok);
            }
            break;

        case SCAN_EXPONENT:
            state = SCAN_DOUBLE;
            has_exponent = true;
            if (c == '+' || c == '-')
            {
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }

                int peek = fgetc(file);
                if (!isdigit(peek))
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
                ungetc(peek, file);
            }
            else if (isdigit(c))
            {
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
            }
            else
            {
                dstr_free(&str_buffer);
                return ERR_LEXICAL;
            }
            break;

        case SCAN_STRING:
            if (c == '"')
            {
                if (line_string)
                {
                    tok->type = TOK_STRING;
                    tok->value.string_value = dstr_take(&str_buffer);
                    dstr_free(&str_buffer);

                    return check_token(sc, tok);
                }
                else
                {
                    int quotation_count = 1;
                    while (quotation_count != 0)
                    {
                        c = fgetc(file);

                        if (c == '"')
                        {
                            quotation_count++;
                        }
                        else
                        {
                            while (quotation_count > 0)
                            {
                                if (!dstr_push(&str_buffer, '"'))
                                {
                                    dstr_free(&str_buffer);
                                    return ERR_INTERNAL;
                                }
                                quotation_count--;
                            }
                        }

                        if (quotation_count == 3)
                        {
                            while ((c = fgetc(file)) == '"')
                            {
                                if (!dstr_push(&str_buffer, '"'))
                                {
                                    dstr_free(&str_buffer);
                                    return ERR_INTERNAL;
                                }
                            }
                            ungetc(c, file);

                            tok->type = TOK_STRING;
                            tok->value.string_value = dstr_take(&str_buffer);
                            dstr_free(&str_buffer);
                            sc->line_count = tmp_line_count;

                            return check_token(sc, tok);
                        }
                    }
                }
            }
            if (c == '\n')
            {
                if (!line_string)
                {
                    tmp_line_count++;
                }
                else
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
            }

            if (c == EOF)
            {
                dstr_free(&str_buffer);

                return ERR_LEXICAL;
            }

            if (c == '\\' && line_string)
            {
                int peek = fgetc(file);
                if (peek == 'n')
                {
                    c = '\n';
                }
                else if (peek == 't')
                {
                    c = '\t';
                }
                else if (peek == '"')
                {
                    c = '"';
                }
                else if (peek == '\\')
                {
                    c = '\\';
                }
                else if (peek == 'r')
                {
                    c = '\r';
                }
                else
                {
                    dstr_free(&str_buffer);
                    return ERR_LEXICAL;
                }
            }

            if (!dstr_push(&str_buffer, c))
            {
                dstr_free(&str_buffer);
                return ERR_INTERNAL;
            }

            break;

        case SCAN_MAIN:
            while (isalpha(c))
            {
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return ERR_INTERNAL;
                }
                c = fgetc(file);
            }
            ungetc(c, file);

            if (strcmp(str_buffer.data, "main") == 0)
            {
                tok->type = TOK_MAIN;
                dstr_free(&str_buffer);
                return check_token(sc, tok);
            }
            else
            {
                dstr_free(&str_buffer);
                return ERR_LEXICAL;
            }

            break;

        default:
            break;
        }
    }
}

/* AI: Claude (Sonnet 5.5), prompt: "doplň do funkce zbylá klíčová slova ze seznamu" */
bool is_keyword(const char *id, token_type *type)
{
    if (strcmp(id, "if") == 0)
    {
        *type = TOK_KW_IF;
        return true;
    }
    else if (strcmp(id, "else") == 0)
    {
        *type = TOK_KW_ELSE;
        return true;
    }
    else if (strcmp(id, "while") == 0)
    {
        *type = TOK_KW_WHILE;
        return true;
    }
    else if (strcmp(id, "return") == 0)
    {
        *type = TOK_KW_RETURN;
        return true;
    }
    else if (strcmp(id, "def") == 0)
    {
        *type = TOK_KW_DEF;
        return true;
    }
    else if (strcmp(id, "do") == 0)
    {
        *type = TOK_KW_DO;
        return true;
    }
    else if (strcmp(id, "then") == 0)
    {
        *type = TOK_KW_THEN;
        return true;
    }
    else if (strcmp(id, "import") == 0)
    {
        *type = TOK_KW_IMPORT;
        return true;
    }
    else if (strcmp(id, "Int") == 0)
    {
        *type = TOK_KW_INT;
        return true;
    }
    else if (strcmp(id, "Double") == 0)
    {
        *type = TOK_KW_DOUBLE;
        return true;
    }
    else if (strcmp(id, "String") == 0)
    {
        *type = TOK_KW_STRING;
        return true;
    }
    else if (strcmp(id, "Unit") == 0)
    {
        *type = TOK_KW_UNIT;
        return true;
    }
    else if (strcmp(id, "val") == 0)
    {
        *type = TOK_KW_VAL;
        return true;
    }
    else if (strcmp(id, "var") == 0)
    {
        *type = TOK_KW_VAR;
        return true;
    }
    /* Klíčová slova pod čarou (významná v rozšířeních) */
    else if (strcmp(id, "Boolean") == 0)
    {
        *type = TOK_KW_BOOLEAN;
        return true;
    }
    else if (strcmp(id, "case") == 0)
    {
        *type = TOK_KW_CASE;
        return true;
    }
    else if (strcmp(id, "class") == 0)
    {
        *type = TOK_KW_CLASS;
        return true;
    }
    else if (strcmp(id, "extension") == 0)
    {
        *type = TOK_KW_EXTENSION;
        return true;
    }
    else if (strcmp(id, "for") == 0)
    {
        *type = TOK_KW_FOR;
        return true;
    }
    else if (strcmp(id, "List") == 0)
    {
        *type = TOK_KW_LIST;
        return true;
    }
    else if (strcmp(id, "match") == 0)
    {
        *type = TOK_KW_MATCH;
        return true;
    }
    else if (strcmp(id, "type") == 0)
    {
        *type = TOK_KW_TYPE;
        return true;
    }

    return false;
}

bool dstr_init(dstring *s)
{
    s->data = malloc(DSTR_INIT_CAP);
    if (s->data == NULL)
    {
        s->len = 0;
        s->cap = 0;
        return false;
    }
    s->data[0] = '\0';
    s->len = 0;
    s->cap = DSTR_INIT_CAP;
    return true;
}

void dstr_free(dstring *s)
{
    free(s->data);
    s->data = NULL;
    s->len = 0;
    s->cap = 0;
}

bool dstr_push(dstring *s, char c)
{
    if (s->len + 1 >= s->cap) // +1 pro '\0'
    {
        char *tmp = realloc(s->data, s->cap * 2);
        if (tmp == NULL)
        {
            return false; // původní buffer zůstává platný
        }
        s->data = tmp;
        s->cap = s->cap * 2;
    }
    s->data[s->len] = c;
    s->data[s->len + 1] = '\0';
    s->len++;
    return true;
}

char *dstr_take(dstring *s)
{
    char *result = s->data;
    s->data = NULL;
    s->len = 0;
    s->cap = 0;
    return result;
}