/**
 * @file ast.h
 * @brief Hlavičkový soubor pro abstraktní syntaktický strom (AST)
 *
 * Projekt: Implementace překladače imperativního jazyka IFJ26
 * Varianta: TRP-izp
 * Autor: Matouš Pekař [xpekarm00]
 */

#ifndef AST_H
#define AST_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/** 
 * @brief Druh uzlu AST
 *
 * Určuje, co uzel představuje a která větev unie v uzlu je platná.
 * Odkazy v komentářích míří do specifikace IFJ26.
 */
typedef enum {
  /* --- Nejvyšší úroveň --- */
  AST_PROGRAM,     /**< kořen: seznam definic nejvyšší úrovně (2) */
  AST_FUNC_DEF,    /**< definice funkce (2.3, 5.10) */
  AST_PARAM,       /**< formální parametr: jméno + typ (2.3) */
  AST_TYPE_ALIAS,  /**< alias typu `type X = ...` (5.5) */
  AST_CASE_CLASS,  /**< datová třída `case class` (5.5) */
  AST_EXTENSION,   /**< blok rozšiřujících metod `extension` (5.9) */

  AST_ARGS_PARAMS_ARRAY, /**< jeden seznam parametrů (u AST_FUNC_DEF) nebo argumentů (u AST_CALL);
                              každý seznam v závorkách je jeden takový uzel (2.3, 5.10) */

  /* --- Příkazy --- */
  AST_BLOCK,       /**< blok příkazů (2.1) */
  AST_VAL_DEF,     /**< definice nemodifikovatelné proměnné (2.2) */
  AST_VAR_DEF,     /**< definice modifikovatelné proměnné (2.2) */
  AST_ASSIGN,      /**< přiřazení (2.2) */
  AST_RETURN,      /**< návrat z funkce, hodnota nepovinná (2.3) */
  AST_WHILE,       /**< cyklus while (2.5) */
  AST_FOR,         /**< cyklus for s generátorem a strážemi (5.3) */
  AST_EXPR_STMT,   /**< výraz stojící jako příkaz (2.1) */

  /* --- Výrazy --- */
  AST_INT_LIT,     /**< celočíselný literál (1.1) */
  AST_DOUBLE_LIT,  /**< desetinný literál (1.1) */
  AST_STR_LIT,     /**< řetězcový literál (1.1) */
  AST_BOOL_LIT,    /**< true / false (5.2) */
  AST_UNIT_LIT,    /**< literál () (1.1) */
  AST_ID,          /**< použití identifikátoru (3) */
  AST_BINOP,       /**< binární operace (3, 5.2, 5.8) */
  AST_UNOP,        /**< unární operace -, +, ! (3, 5.2) */
  AST_IF,          /**< if jako příkaz i výraz (2.4, 5.2, 5.3) */
  AST_CALL,        /**< volání: volaný výraz + seznamy argumentů (2.3, 5.10) */
  AST_MEMBER,      /**< přístup ke členu `vyraz.id` (5.4, 5.5, 5.8, 5.9) */
  AST_RANGE,       /**< rozsah `to` / `until` / `by` (5.3) */
  AST_LIST_LIT,    /**< seznam `List(...)` (5.8) */
  AST_LAMBDA,      /**< anonymní funkce (5.7) */
  AST_MATCH,       /**< výraz match (5.5) */
  AST_CASE,        /**< jedna větev case: vzor, stráž, tělo (5.5) */
  AST_INTERP_STR,  /**< interpolovaný řetězec s"..." (5.6) */

  /* --- Vzory uvnitř case (5.5) --- */
  AST_PAT_LIT,      /**< literál */
  AST_PAT_TYPED,    /**< `id: typ` */
  AST_PAT_CTOR,     /**< konstruktor datové třídy `Point(a, b)` */
  AST_PAT_WILDCARD, /**< zástupný vzor `_` */

  /* --- Typy --- */
  AST_TYPE_NAMED,  /**< Int, Double, String, Boolean, Unit nebo jméno (1.3, 5.5) */
  AST_TYPE_FUNC,   /**< funkční typ `(T1, T2) => R` (5.7) */
  AST_TYPE_UNION,  /**< sjednocení `T1 | T2` (5.5) */
  AST_TYPE_LIST    /**< `List[T]` (5.8) */
} ast_kind_t;

/** 
 * @brief Binární operátory (uzel AST_BINOP)
 *
 * Operátor + slouží pro sčítání i konkatenaci řetězců,
 * rozliší je až sémantická analýza podle typů operandů (3).
 */
typedef enum {
  AST_OP_ADD,    /**< + (3) */
  AST_OP_SUB,    /**< - (3) */
  AST_OP_MUL,    /**< * (3) */
  AST_OP_DIV,    /**< / (3) */
  AST_OP_LT,     /**< < (3) */
  AST_OP_LE,     /**< <= (3) */
  AST_OP_GT,     /**< > (3) */
  AST_OP_GE,     /**< >= (3) */
  AST_OP_EQ,     /**< == (3) */
  AST_OP_NEQ,    /**< != (3) */
  AST_OP_AND,    /**< && (5.2) */
  AST_OP_OR,     /**< || (5.2) */
  AST_OP_CONCAT  /**< ++ konkatenace seznamů (5.8) */
} ast_binop_t;
 
/**
 * @brief Unární operátory (uzel AST_UNOP)
 */
typedef enum {
  AST_UOP_NEG,   /**< unární - (3) */
  AST_UOP_PLUS,  /**< unární + (3) */
  AST_UOP_NOT    /**< ! (5.2) */
} ast_unop_t;

/**
 * @brief Vestavěné typy jazyka IFJ26 (větev type_named uzlu AST_TYPE_NAMED)
 *
 * AST_BUILTIN_NONE znamená uživatelský typ (alias nebo datová třída),
 * jehož jméno je uloženo v položce name.
 */
typedef enum {
  AST_BUILTIN_NONE,    /**< uživatelský typ, viz name (5.5) */
  AST_BUILTIN_INT,     /**< Int (1.3) */
  AST_BUILTIN_DOUBLE,  /**< Double (1.3) */
  AST_BUILTIN_STRING,  /**< String (1.3) */
  AST_BUILTIN_BOOLEAN, /**< Boolean (1.3, 5.2) */
  AST_BUILTIN_UNIT     /**< Unit (1.3) */
} ast_builtin_t;

struct ast_node;

typedef struct {
  size_t capacity;
  size_t node_count;
  struct ast_node** data_items;
} ast_node_array_t;


 /**< jeden seznam parametrů (u AST_FUNC_DEF) nebo argumentů (u AST_CALL);
      každý seznam v závorkách je jeden takový uzel (2.3, 5.10) */
struct ast_node {
  ast_kind_t kind;
  int column;
  int row;
  struct ast_node* data_type;

  union {
    struct {
      struct ast_node* operand;
      ast_unop_t unop_kind;
    } unop;

    struct {
      struct ast_node* left_operand;
      struct ast_node* right_operand;
      ast_binop_t binop_operator;
    } binop;
    
    struct {
      ast_node_array_t statements;
    } block;

    struct {
      int64_t int_num;
    } lit_int;

    struct {
      double double_num;
    } lit_double;
    
    struct {
      bool bool_value;
    } lit_bool;

    //Řetězec vlastní uzel a uvolní se s ním
    struct {
      char* string_value;
    } lit_string;

    //Řetězec vlastní uzel a uvolní se s ním
    struct {
      char* name;
    } id;

    struct {
      ast_builtin_t builtin;
      char* name;
    } type_named;

    struct {
      struct ast_node* value;
      struct ast_node* declared_type;
      struct ast_node* variable_name;
    } shared_def;

    struct {
      struct ast_node* value;
      struct ast_node* target;
    } assign;

    struct {
      struct ast_node* value;
    } ret_node;

    struct {
      struct ast_node* body;
      struct ast_node* condition;
    } while_loop;

    struct {
      struct ast_node* condition;
      struct ast_node* then_branch;
      struct ast_node* else_branch;
    } if_condition;

    struct {
      struct ast_node* expression;
    } expr_stmt;

    struct {
      ast_node_array_t list_array;
    } params_args_array;

    struct {
      ast_node_array_t body;
    } program;

    struct {
      struct ast_node* declared_type;
      struct ast_node* variable_name;
    } param;

    struct {
      struct ast_node* func_name;
      ast_node_array_t params_array;
      struct ast_node* return_type;
      bool is_main;
      struct ast_node* body;
    } func_def;

    struct {
      ast_node_array_t args_array;
      struct ast_node* called_expression;
    } call;
  };
};

typedef struct ast_node ast_node_t;

/**
 * @brief Sdílené typové uzly pro vestavěné typy
 *
 * Existují v programu právě jednou. Ostatní moduly
 * na ně pouze ukazují, typicky z položky data_type. Vestavěné typy
 * lze proto porovnávat porovnáním ukazatelů, např.
 * node->data_type == &ast_type_int.
 *
 * Nejsou alokované dynamicky, a proto se NIKDY nesmí uvolnit.
 * Proto se také nesmí vložit do žádného ast_node_array_t ani jako
 * potomek jiného uzlu. Parser si pro typy zapsané ve zdrojovém kódu
 * vždy vytváří vlastní uzly AST_TYPE_NAMED.
 */
extern ast_node_t ast_type_int;
extern ast_node_t ast_type_double;
extern ast_node_t ast_type_string;
extern ast_node_t ast_type_boolean;
extern ast_node_t ast_type_unit;

/**
 * @brief Inicializuje pole pro uzly v AST.
 * @param node_array Existující pole uzlů
 */
void ast_node_array_init(ast_node_array_t* node_array);

/**
 * @brief Rekurzivně uvolní všechny uzly uvnitř v poli, včetně jejich podstromů,
 * a poté samotné data_items. Pole nastaví do prázdného stavu. 
 * @param node_array Existující pole uzlů
 */
void ast_node_array_free(ast_node_array_t* node_array);

/**
 * @brief Přidá nový uzel do pole a pokud je potřeba, tak i realokuje
 * @param node_array Existující pole uzlů, do kterého přidáváme ukazatel na uzel
 * @param node Ukazatel na uzel, který je přidáván
 * @return Vrací bool hodnotu true při úspěšném přidání, naopak false pokud se nepodaří přidat
 * nebo se nepovede realokování pole. Při chybné realokování se pole nezmění a uzel nebyl přidán, 
 * proto ho volající musí uvolnit
 */
bool ast_node_array_add(ast_node_array_t* node_array, ast_node_t* node);
#endif // AST_H