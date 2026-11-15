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

/**
 * @brief Vygeneruje jednu uživatelskú funkciu.
 */
static int gen_function(generator_t *gen, ast_node_t *func) {
  const char *name = func->func_def.func_name->id.name;

  gen->current_func = func;

  printf("LABEL $%s\n", name);
  printf("PUSHFRAME\n");
  printf("DEFVAR LF@$retval\n");
  printf("MOVE LF@$retval nil@nil\n");

  printf("LABEL $%s$end\n", name);
  printf("POPFRAME\n");
  printf("RETURN\n");
  return ERR_OK;
}

int generate_code(ast_node_t *program) {
  generator_t gen;
  ast_node_t *main_func = NULL;
  int err = ERR_OK;

  if (program == NULL || program->kind != AST_PROGRAM)
    return ERR_INTERNAL;

  gen.program = program;
  gen.current_func = NULL;

  // hladanie main
  for (size_t i = 0; i < program->program.body.node_count; i++) {
    ast_node_t *node = program->program.body.data_items[i];
    if (node->kind == AST_FUNC_DEF && node->func_def.is_main)
      main_func = node;
  }
  if (main_func == NULL)
    return ERR_INTERNAL;
  // zaciatok programu
  printf(".IFJcode26\n");
  printf("CREATEFRAME\n");
  printf("CALL $%s\n", main_func->func_def.func_name->id.name);
  printf("EXIT int@0\n");

  // vsetky ostatne funkcie programu
  for (size_t i = 0; i < program->program.body.node_count; i++) {
    ast_node_t *node = program->program.body.data_items[i];
    if (node->kind == AST_FUNC_DEF) {
      err = gen_function(&gen, node);
      if (err != ERR_OK)
        break;
    }
  }

  return err;
}