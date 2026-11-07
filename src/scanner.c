/**
 * @file scanner.c
 * @brief Implementace lexikálního analyzátoru
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#include "scanner.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#define DSTR_INIT_CAP 16

typedef enum
{
    SCAN_START,
    SCAN_ID,
    SCAN_INT,
    SCAN_DOUBLE,
    SCAN_EXPONENT,
    SCAN_STRING,
} scanner_state;

int get_next_token(scanner *sc, token *tok)
{
    FILE *file = sc->file;

    if (sc->at_line_start)
    {
        sc->at_line_start = false;
        int c = fgetc(file);

        if (c == EOF)
        {
            tok->type = TOK_EOF;
            return EXIT_SUCCESS;
        }
        else if (c != '\t')
        {
            // todo add error handling codes
            return EXIT_FAILURE;
        }
        else
        {
            ungetc(c, file);
        }
    }
    scanner_state state = SCAN_START;
    int c;
    bool line_string = true;
    int tmp_line_count = sc->line_count;

    dstring str_buffer;
    if (!dstr_init(&str_buffer))
    {
        return EXIT_FAILURE;
    }

    while (true)
    {
        c = fgetc(file);
        switch (state)
        {
        case SCAN_START:
            if (isalpha(c) || c == '_')
            {
                int peek = fgetc(file);
                if (c == '_' && (!isalnum(peek) && peek != '_'))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
                ungetc(peek, file);

                state = SCAN_ID;
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
            }
            else if (isdigit(c))
            {
                state = SCAN_INT;
                if (c == '0') // pokud je první znak nula, následující znak nesmí být číslo
                {
                    int peek = fgetc(file);
                    if (isdigit(peek))
                    {
                        dstr_free(&str_buffer);
                        return EXIT_FAILURE;
                    }
                    else
                    {
                        ungetc(peek, file);
                    }
                }

                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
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
                    return EXIT_SUCCESS;
                }
                else
                {
                    ungetc(peek, file);
                }

                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
            }
            else if (c == '+')
            {
                tok->type = TOK_PLUS;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == '-')
            {
                tok->type = TOK_MINUS;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == '*')
            {
                tok->type = TOK_STAR;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == EOF)
            {
                tok->type = TOK_EOF;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == '=')
            {
                int peek = fgetc(file);
                if (peek == '=')
                {
                    tok->type = TOK_EQ;
                    dstr_free(&str_buffer);
                    return EXIT_SUCCESS;
                }
                else
                {
                    ungetc(peek, file);
                }
                tok->type = TOK_ASSIGN;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == '!')
            {
                int peek = fgetc(file);
                if (peek == '=')
                {
                    tok->type = TOK_NEQ;
                    dstr_free(&str_buffer);
                    return EXIT_SUCCESS;
                }
                else
                {
                    ungetc(peek, file);
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
            }
            else if (c == '>')
            {
                int peek = fgetc(file);
                if (peek == '=')
                {
                    tok->type = TOK_GE;
                    dstr_free(&str_buffer);

                    return EXIT_SUCCESS;
                }
                else
                {
                    ungetc(peek, file);
                }
                tok->type = TOK_GT;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == '<')
            {
                int peek = fgetc(file);
                if (peek == '=')
                {
                    tok->type = TOK_LE;
                    dstr_free(&str_buffer);

                    return EXIT_SUCCESS;
                }
                else
                {
                    ungetc(peek, file);
                }
                tok->type = TOK_LT;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == '\n')
            {
                tok->type = TOK_NEWLINE;
                sc->line_count++;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == '"')
            {
                state = SCAN_STRING;

                int peek = fgetc(file);
                if (peek == '"')
                {
                    peek = fgetc(file);
                    if (peek != '"')
                    {
                        tok->type = TOK_STRING;
                        tok->value.string_value = dstr_take(&str_buffer);
                        tok->line = sc->line_count;
                        dstr_free(&str_buffer);
                        ungetc(peek, file);
                        return EXIT_SUCCESS;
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

                return EXIT_SUCCESS;
            }
            else if (c == ')')
            {
                tok->type = TOK_RPAR;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == ',')
            {
                tok->type = TOK_COMMA;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == ';')
            {
                tok->type = TOK_SEMI;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == ':')
            {
                tok->type = TOK_COLON;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }
            else if (c == '/')
            {
                int peek = fgetc(file);
                if (peek == '/')
                {
                    while (c != '\n' && c != EOF)
                    {
                        c = fgetc(file);
                    }
                    ungetc(c, file);
                }
                else if (peek == '*')
                {
                    int previous = 0;
                    tmp_line_count = sc->line_count;
                    while (true)
                    {
                        c = fgetc(file);
                        if (c == EOF)
                        {
                            dstr_free(&str_buffer);
                            return EXIT_FAILURE;
                        }
                        if (c == '\n')
                        {
                            tmp_line_count++;
                        }
                        if (previous == '*' && c == '/')
                        {
                            sc->line_count = tmp_line_count;
                            break;
                        }
                        previous = c;
                    }
                }
                else
                {
                    ungetc(peek, file);
                    tok->type = TOK_SLASH;
                    dstr_free(&str_buffer);

                    return EXIT_SUCCESS;
                }
            }
            else if (c == '@')
            {
                tok->type = TOK_AT;
                dstr_free(&str_buffer);

                return EXIT_SUCCESS;
            }

            break;

        case SCAN_ID:
            if (isalnum(c) || c == '_')
            {
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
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
                    tok->type = TOK_ID;
                    tok->value.id_value = dstr_take(&str_buffer);
                }
                dstr_free(&str_buffer);
                tok->line = sc->line_count;
                return EXIT_SUCCESS;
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
                        return EXIT_FAILURE;
                    }
                    ungetc(peek, file);
                }
                else
                {
                    if (!dstr_push(&str_buffer, c))
                    {
                        dstr_free(&str_buffer);
                        return EXIT_FAILURE;
                    }
                }
            }
            else if (c == '.')
            {
                int peek = fgetc(file);
                if (!isdigit(peek))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
                else
                {
                    ungetc(peek, file);
                }

                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
                state = SCAN_DOUBLE;
            }
            else if (c == 'e' || c == 'E')
            {
                state = SCAN_EXPONENT;
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
                int peek = fgetc(file);
                if (peek != '+' && peek != '-' && !isdigit(peek))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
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
                tok->value.int_value = atoi(str_buffer.data);
                dstr_free(&str_buffer);
                tok->line = sc->line_count;
                return EXIT_SUCCESS;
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
                        return EXIT_FAILURE;
                    }
                    ungetc(peek, file);
                }
                else
                {
                    if (!dstr_push(&str_buffer, c))
                    {
                        dstr_free(&str_buffer);
                        return EXIT_FAILURE;
                    }
                }
            }
            else if (c == 'e' || c == 'E')
            {
                state = SCAN_EXPONENT;
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
                int peek = fgetc(file);
                if (peek != '+' && peek != '-' && !isdigit(peek))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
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
                        return EXIT_FAILURE;
                    }
                }
                else
                {
                    ungetc(c, file);
                }
                tok->type = TOK_DOUBLE;
                tok->value.double_value = atof(str_buffer.data);
                dstr_free(&str_buffer);
                tok->line = sc->line_count;
                return EXIT_SUCCESS;
            }
            break;

        case SCAN_EXPONENT:
            state = SCAN_DOUBLE;
            if (c == '+' || c == '-')
            {
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }

                int peek = fgetc(file);
                if (!isdigit(peek))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
                ungetc(peek, file);
            }
            else if (isdigit(c))
            {
                if (!dstr_push(&str_buffer, c))
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
            }
            else
            {
                dstr_free(&str_buffer);
                return EXIT_FAILURE;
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
                    tok->line = sc->line_count;
                    return EXIT_SUCCESS;
                }
                else
                {
                    int peek = fgetc(file);
                    if (peek == '"')
                    {
                        peek = fgetc(file);
                        if (peek == '"')
                        {
                            tok->type = TOK_STRING;
                            tok->value.string_value = dstr_take(&str_buffer);
                            dstr_free(&str_buffer);
                            sc->line_count = tmp_line_count;
                            tok->line = sc->line_count;
                            return EXIT_SUCCESS;
                        }
                        else
                        {
                            dstr_free(&str_buffer);
                            tok->line = sc->line_count;

                            return EXIT_FAILURE;
                        }
                    }
                    else
                    {
                        dstr_free(&str_buffer);
                        tok->line = sc->line_count;

                        return EXIT_FAILURE;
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
                    tok->line = sc->line_count;
                    return EXIT_FAILURE;
                }
            }

            if (c == EOF)
            {
                dstr_free(&str_buffer);
                tok->line = sc->line_count;
                return EXIT_FAILURE;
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
                else
                {
                    dstr_free(&str_buffer);
                    return EXIT_FAILURE;
                }
            }

            if (!dstr_push(&str_buffer, c))
            {
                dstr_free(&str_buffer);
                return EXIT_FAILURE;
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