/* sq_emit.h — JSON symbol emission for the -S flag
 *
 * NOT part of upstream squirrel.  Companion to sq_emit.c.
 */

#ifndef SQ_EMIT_H
#define SQ_EMIT_H

/* Set to 1 by the -S command-line flag.
 * When 0 the hook functions are no-ops (the default). */
extern int g_emit_symbols;

/* Call before loading each source file so events carry the right filename. */
void sq_set_source_name(const char *name);

/* Hook implementations — called from sqcompiler.cpp via sq_hooks.h macros. */
void sq_hook_table_key      (const char *name, int line);
void sq_hook_member_access  (const char *name, int line);
void sq_hook_ident          (const char *name, int line);
void sq_hook_newslot_table  (int line);
void sq_hook_double_colon   (void);
void sq_hook_subscript_end  (void);
void sq_hook_delete_start   (void);
void sq_hook_delete_end     (void);
void sq_hook_class_name_push(void);
void sq_hook_class_name_pop (void);

/* FUNC_DEF: called from FunctionStatement + CreateFunction in sqcompiler.cpp */
void sq_hook_func_def_begin    (void);
void sq_hook_func_qualifier    (const char *name);
void sq_hook_func_param        (const char *name);
void sq_hook_func_def_emit     (int line);
/* For FunctionExp (anonymous / slot-assignment forms: X.Y <- function/lambda) */
void sq_hook_func_exp_start    (void);

/* DOC: called from sqlexer.cpp when a /// comment is encountered */
void sq_hook_doc               (const char *text, int line);

#endif /* SQ_EMIT_H */
