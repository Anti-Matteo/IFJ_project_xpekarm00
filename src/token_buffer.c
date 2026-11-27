/**
 * @file token_buffer.c
 * @brief Implementace bufferu tokenů pro parser.
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Šimon Špaček [xspaces00]
 */

#include "errors.h"
#include "parser_internal.h"
#include <stdlib.h>

void tok_buffer_init(token_buffer *tb, FILE *file)
{
    scanner_init(&tb->sc, file);
    tb->head = 0;
    tb->count = 0;
}

void tok_buffer_destroy(token_buffer *tb)
{
    for (size_t i = 0; i < tb->count; i++)
    {
        size_t target_idx = (tb->head + i) % TOKEN_BUFFER_CAP;

        if (tb->buf[target_idx].type == TOK_ID)
        {
            free(tb->buf[target_idx].value.id_value);
        }
        else if (tb->buf[target_idx].type == TOK_STRING)
        {
            free(tb->buf[target_idx].value.string_value);
        }
    }

    tb->head = 0;
    tb->count = 0;
    scanner_destroy(&tb->sc);
}

int tok_buffer_peek(size_t index, token_buffer *tb, token *tok)
{
    if (index >= TOKEN_BUFFER_CAP)
    {
        return ERR_INTERNAL;
    }

    while (tb->count <= index)
    {
        size_t target_idx = (tb->head + tb->count) % TOKEN_BUFFER_CAP;
        int result = get_next_token(&tb->sc, &tb->buf[target_idx]);

        if (result != ERR_OK)
        {
            return result;
        }

        tb->count++;
    }

    size_t final_idx = (tb->head + index) % TOKEN_BUFFER_CAP;
    *tok = tb->buf[final_idx];

    return ERR_OK;
}

void tok_buffer_consume(token_buffer *tb)
{
    if (tb->count == 0)
    {
        return;
    }

    if (tb->buf[tb->head].type == TOK_ID)
    {
        free(tb->buf[tb->head].value.id_value);
    }
    else if (tb->buf[tb->head].type == TOK_STRING)
    {
        free(tb->buf[tb->head].value.string_value);
    }

    tb->head = (tb->head + 1) % TOKEN_BUFFER_CAP;
    tb->count--;
}

char *tok_buffer_take_str(token_buffer *tb)
{
    if (tb->count == 0)
    {
        return NULL;
    }

    token *tok = &tb->buf[tb->head];

    if (tok->type != TOK_ID && tok->type != TOK_STRING)
    {
        return NULL;
    }

    char *str_value = NULL;

    if (tok->type == TOK_ID)
    {
        str_value = tok->value.id_value;
        tok->value.id_value = NULL;
    }
    else if (tok->type == TOK_STRING)
    {
        str_value = tok->value.string_value;
        tok->value.string_value = NULL;
    }

    return str_value;
}
