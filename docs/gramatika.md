NL = "had_newline == true"
expr je výraz zpracovaný precedenční analýzou
Token smí mít NL jen tam, kde to pravidla výslovně uvádí (NL, začátek příkazu v statementList, TOK_INDENT, TOK_DEDENT). Jinde je NL chyba 2.

-----------------------------------------------------------------------------------------------------

(1) Program -> TOK_KW_IMPORT TOK_ID /* musí mít hodnotu ifj26 */ TOK_PERIOD TOK_STAR FunctionList TOK_EOF

(2) FunctionList -> Function FunctionList
(3)              |  /* ε (epsilon - konec souboru) */

(4) Function -> NL OptMain TOK_KW_DEF TOK_ID TOK_LPAR ParamList TOK_RPAR OptType TOK_ASSIGN FunctionBody

(5) OptMain -> TOK_MAIN OptMainSuffix
(6)         |  /* ε */

(7) OptMainSuffix -> NL
(8)              |  /* ε (pokud je def na stejném řádku) */

(9) OptType -> TOK_COLON Type
(10)        |  /* ε (typ lze v určitých případech odvodit) */

(11) ParamList -> Param NonEmptyParamListOpt
(12)          |  /* ε (prázdný seznam parametrů) */

(13) NonEmptyParamListOpt -> TOK_COMMA AfterComma
(14)                      |  /* ε */

(15) AfterComma -> Param NonEmptyParamListOpt
(16)            | NL /* ε */ // koncová čárka před novým řádkem

(17) Param -> TOK_ID TOK_COLON Type

(18) Type -> TOK_KW_INT
(19)      | TOK_KW_DOUBLE
(20)      | TOK_KW_STRING
(21)      | TOK_KW_UNIT

(22) FunctionBody -> Block
(23)               | InlineExprOrCall

(24) Block -> TOK_INDENT statementList TOK_DEDENT

(25) statementList -> statement afterStatementEnd

(26) afterStatementEnd -> TOK_SEMI afterSemi 
(27)                    | NL statementList
(28)                    | /* ε */

(29) afterSemi -> statementList
(30)           | /* ε */

(31) statement -> TOK_KW_VAL TOK_ID OptType TOK_ASSIGN InlineExprOrCall
(32)            | TOK_KW_VAR TOK_ID OptType TOK_ASSIGN InlineExprOrCall
(33)            | TOK_ID TOK_ASSIGN InlineExprOrCall   /*rozlišují se podle dvou tokenů (peek(1))*/
(34)            | ExprOrCall /*rozlišují se podle dvou tokenů (peek(1))*/
(35)            | TOK_KW_RETURN AfterReturn
(36)            | TOK_KW_IF expr TOK_KW_THEN Block NL TOK_KW_ELSE Block
(37)            | TOK_KW_WHILE expr TOK_KW_DO Block

(38) AfterReturn -> InlineExprOrCall
(39)             | /* ε */ /* když další token je ;, DEDENT nebo má NL */

(40) Arg -> TOK_INT
(41)     | TOK_DOUBLE
(42)     | TOK_STRING
(43)     | TOK_ID
(44)     | TOK_LPAR TOK_RPAR

(45) ArgList -> Arg NonEmptyArgListOpt
(46)         | /* ε */

(47) NonEmptyArgListOpt -> TOK_COMMA ArgsAfterComma
(48)                    | /* ε */

(49) ArgsAfterComma -> Arg NonEmptyArgListOpt
(50)                | NL /* ε */ // koncová čárka před novým řádkem

(51) ExprOrCall -> expr /*rozlišují se podle dvou tokenů (peek(1))*/
(52)             | TOK_ID TOK_LPAR ArgList TOK_RPAR /*rozlišují se podle dvou tokenů (peek(1))*/

(53) InlineExprOrCall -> ExprOrCall /*první token nesmí mít NL*/