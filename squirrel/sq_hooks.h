/* sq_hooks.h — symbol emission hooks for sqcompiler.cpp
 *
 * This file is NOT part of the upstream squirrel distribution.
 * It is included by sqcompiler.cpp to fire callbacks at key parse events,
 * enabling external symbol analysis tools.
 *
 * All logic lives in sq/sq_emit.c.  This header is intentionally minimal
 * so sqcompiler.cpp stays untouched aside from the include + two call sites.
 *
 * Hook semantics:
 *   SQ_HOOK_TABLE_KEY(svalue, line)
 *       Fires for every literal table key:  { mykey = ... }
 *       svalue — the identifier string (valid until Expect() is called)
 *       line   — source line of the key token
 *
 *   SQ_HOOK_MEMBER_ACCESS(svalue, line)
 *       Fires for every dotted member access:  obj.member
 *       svalue — the identifier after the dot (valid until Expect() is called)
 *       line   — source line of the member token
 */

#ifndef SQ_HOOKS_H
#define SQ_HOOKS_H

#ifdef __cplusplus
extern "C" {
#endif

void sq_hook_table_key      (const char *name, int line);
void sq_hook_member_access  (const char *name, int line);
void sq_hook_ident          (const char *name, int line);
void sq_hook_class_name_push(void);
void sq_hook_class_name_pop (void);
void sq_hook_newslot_table  (int line);
void sq_hook_double_colon   (void);
void sq_hook_subscript_end  (void);
void sq_hook_delete_start   (void);
void sq_hook_delete_end     (void);
void sq_hook_func_def_begin (void);
void sq_hook_func_qualifier (const char *name);
void sq_hook_func_param     (const char *name);
void sq_hook_func_def_emit  (int line);
void sq_hook_func_exp_start (void);
void sq_hook_doc            (const char *text, int line);
void sq_hook_table_open     (int line);
void sq_hook_table_close    (void);
void sq_hook_computed_key   (int line);
void sq_hook_newslot        (int line);

#ifdef __cplusplus
}
#endif

#define SQ_HOOK_TABLE_KEY(svalue, line)      sq_hook_table_key    ((const char*)(svalue), (int)(line))
#define SQ_HOOK_MEMBER_ACCESS(svalue, line)  sq_hook_member_access((const char*)(svalue), (int)(line))
#define SQ_HOOK_IDENT(svalue, line)          sq_hook_ident        ((const char*)(svalue), (int)(line))
#define SQ_HOOK_CLASS_NAME_PUSH()            sq_hook_class_name_push()
#define SQ_HOOK_CLASS_NAME_POP()             sq_hook_class_name_pop()
#define SQ_HOOK_NEWSLOT_TABLE(line)          sq_hook_newslot_table((int)(line))
#define SQ_HOOK_DOUBLE_COLON()               sq_hook_double_colon()
#define SQ_HOOK_SUBSCRIPT_END()              sq_hook_subscript_end()
#define SQ_HOOK_DELETE_START()               sq_hook_delete_start()
#define SQ_HOOK_DELETE_END()                 sq_hook_delete_end()
#define SQ_HOOK_FUNC_DEF_BEGIN()             sq_hook_func_def_begin()
#define SQ_HOOK_FUNC_QUALIFIER(name)         sq_hook_func_qualifier((const char*)(name))
#define SQ_HOOK_FUNC_PARAM(name)             sq_hook_func_param((const char*)(name))
#define SQ_HOOK_FUNC_DEF_EMIT(line)          sq_hook_func_def_emit((int)(line))
#define SQ_HOOK_FUNC_EXP_START()             sq_hook_func_exp_start()
#define SQ_HOOK_DOC(text, line)              sq_hook_doc((const char*)(text), (int)(line))
#define SQ_HOOK_TABLE_OPEN(line)             sq_hook_table_open((int)(line))
#define SQ_HOOK_TABLE_CLOSE()                sq_hook_table_close()
#define SQ_HOOK_COMPUTED_KEY(line)           sq_hook_computed_key((int)(line))
#define SQ_HOOK_NEWSLOT(line)                sq_hook_newslot((int)(line))

#endif /* SQ_HOOKS_H */
