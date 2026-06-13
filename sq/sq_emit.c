/* sq_emit.c — implementation of symbol emission hooks
 *
 * NOT part of upstream squirrel.
 *
 * Output format: one JSON object per line on stdout.
 *
 *   {"e":"IDENT",        "f":"<file>","l":<line>,"n":"<name>"}
 *   {"e":"MEMBER",       "f":"<file>","l":<line>,"n":"<member>"}
 *   {"e":"CLASS_MEMBER", "f":"<file>","l":<line>,"n":"<member>"}
 *   {"e":"KEY",          "f":"<file>","l":<line>,"n":"<key>"}
 *   {"e":"NEWSLOT_TABLE","f":"<file>","l":<line>,"n":"<slot>"}
 *
 * IDENT        — bare identifier starting an expression (chain root)
 * MEMBER       — .property access:  obj.member
 * CLASS_MEMBER — .property in a class name path:  class ::Foo.Bar
 * KEY          — table/class literal key definition:  { mykey = ... }
 * NEWSLOT_TABLE— slot assignment whose RHS is a table literal:  obj.slot <- { ... }
 *                "n" carries the slot name (last MEMBER/IDENT on that line)
 *
 * Events are flushed immediately so output is in parse order even if
 * compilation is later aborted by an error.
 */

#include "sq_emit.h"
#include <stdio.h>
#include <string.h>

int g_emit_symbols = 0;

static const char *g_source_name        = NULL;
static int         g_in_class_name_path = 0;
/* Set after a subscript ] — LHS slot name is dynamic, suppress NEWSLOT_TABLE.
 * Reset whenever a .member access follows (which gives a known static name). */
static int         g_lhs_was_subscript  = 0;
/* Set when :: was just parsed — the next member_access is the global root name
 * and should be emitted as IDENT (new chain root), not MEMBER. */
static int         g_double_colon_root  = 0;
/* Set inside a delete expression — suppress all member events so delete
 * operations are never flagged as missing-key accesses. */
static int         g_in_delete          = 0;

/* Last identifier/member name seen on the current line — used by
 * sq_hook_newslot_table to embed the slot name without Python needing to
 * correlate backward through the event stream. */
#define LAST_NAME_MAX 256
static char g_last_name[LAST_NAME_MAX]       = "";
static int  g_last_name_line                 = -1;
/* Root IDENT of the current expression chain — updated by sq_hook_ident.
 * Used by sq_hook_func_exp_start to reconstruct  owner.key <- function(). */
static char g_last_ident_root[LAST_NAME_MAX] = "";

/* ── FUNC_DEF accumulator ────────────────────────────────────────────────── *
 * FunctionStatement calls func_def_begin, then func_qualifier for each
 * identifier in the  function A::B::C(...)  chain, then CreateFunction
 * calls func_param for each param.  func_def_emit flushes the full event:
 *
 *   {"e":"FUNC_DEF","f":"<file>","l":<line>,"owner":"A.B","n":"C","p":["x","y"]}
 *
 * owner is the dot-joined qualifier chain minus the last name (the key).
 * Single-name functions (no ::) have owner = "".
 */
#define FUNC_NAME_CAP  128
#define FUNC_QUAL_CAP  6
#define FUNC_PARAM_CAP 20

static char g_fq[FUNC_QUAL_CAP][FUNC_NAME_CAP];
static int  g_fq_n = 0;
static char g_fp[FUNC_PARAM_CAP][FUNC_NAME_CAP];
static int  g_fp_n = 0;

static void store_last_name(const char *name, int line)
{
    strncpy(g_last_name, name, LAST_NAME_MAX - 1);
    g_last_name[LAST_NAME_MAX - 1] = '\0';
    g_last_name_line = line;
}

void sq_set_source_name(const char *name)
{
    g_source_name = name;
}

/* Write a JSON-safe string (escapes \ and " only). */
static void emit_str(const char *s)
{
    for (; *s; ++s) {
        if (*s == '"' || *s == '\\') putchar('\\');
        putchar(*s);
    }
}

static void emit_header(const char *event, int line)
{
    printf("{\"e\":\"%s\",\"f\":\"", event);
    emit_str(g_source_name ? g_source_name : "");
    printf("\",\"l\":%d,\"n\":\"", line);
}

void sq_hook_table_key(const char *name, int line)
{
    if (!g_emit_symbols) return;
    store_last_name(name, line);
    emit_header("KEY", line);
    emit_str(name);
    puts("\"}");
    fflush(stdout);
}

void sq_hook_member_access(const char *name, int line)
{
    if (!g_emit_symbols) return;
    if (g_in_delete) return;  /* delete obj.key — don't flag as missing access */
    g_lhs_was_subscript = 0;  /* .member resets: slot name is now known */
    store_last_name(name, line);
    if (g_double_colon_root && !g_in_class_name_path) {
        /* :: access in normal expression — treat as chain root (IDENT) so that
         * ::A <- ::B.A... does not merge the LHS and RHS into one chain. */
        g_double_colon_root = 0;
        /* This is effectively a new IDENT root (::Name), update accordingly. */
        strncpy(g_last_ident_root, name, LAST_NAME_MAX - 1);
        g_last_ident_root[LAST_NAME_MAX - 1] = '\0';
        emit_header("IDENT", line);
    } else {
        /* Class name path always uses CLASS_MEMBER regardless of :: context,
         * so that  class ::Foo.Bar  correctly registers Bar as a key of Foo. */
        g_double_colon_root = 0;
        emit_header(g_in_class_name_path ? "CLASS_MEMBER" : "MEMBER", line);
    }
    emit_str(name);
    puts("\"}");
    fflush(stdout);
}

void sq_hook_ident(const char *name, int line)
{
    if (!g_emit_symbols) return;
    strncpy(g_last_ident_root, name, LAST_NAME_MAX - 1);
    g_last_ident_root[LAST_NAME_MAX - 1] = '\0';
    store_last_name(name, line);
    emit_header("IDENT", line);
    emit_str(name);
    puts("\"}");
    fflush(stdout);
}

void sq_hook_newslot_table(int line)
{
    if (!g_emit_symbols) return;
    /* Suppress if the LHS ended with a subscript: the slot name is a runtime
     * value (e.g. SomeTable[name] <- {}) and cannot be known statically. */
    if (g_lhs_was_subscript) { g_lhs_was_subscript = 0; return; }
    /* g_last_name holds the most recent MEMBER/IDENT name.  Parse order
     * guarantees it is the LHS slot name: the hook fires immediately after
     * Lex() advances past '<-', before any RHS events can overwrite it. */
    const char *slot = g_last_name;
    emit_header("NEWSLOT_TABLE", line);
    emit_str(slot);
    puts("\"}");
    fflush(stdout);
}

void sq_hook_double_colon(void)
{
    if (!g_emit_symbols) return;
    g_double_colon_root = 1;
}

void sq_hook_delete_start(void)
{
    if (!g_emit_symbols) return;
    g_in_delete++;
}

void sq_hook_delete_end(void)
{
    if (!g_emit_symbols) return;
    if (g_in_delete > 0) g_in_delete--;
}

void sq_hook_subscript_end(void)
{
    if (!g_emit_symbols) return;
    g_lhs_was_subscript = 1;
}

void sq_hook_class_name_push(void)
{
    if (!g_emit_symbols) return;
    g_in_class_name_path++;
}

void sq_hook_class_name_pop(void)
{
    if (!g_emit_symbols) return;
    if (g_in_class_name_path > 0) g_in_class_name_path--;
}

/* ── FUNC_DEF hooks ──────────────────────────────────────────────────────── */

void sq_hook_func_def_begin(void)
{
    if (!g_emit_symbols) return;
    g_fq_n = 0;
    g_fp_n = 0;
}

void sq_hook_func_qualifier(const char *name)
{
    if (!g_emit_symbols) return;
    if (g_fq_n < FUNC_QUAL_CAP) {
        strncpy(g_fq[g_fq_n], name, FUNC_NAME_CAP - 1);
        g_fq[g_fq_n][FUNC_NAME_CAP - 1] = '\0';
        g_fq_n++;
    }
}

void sq_hook_func_param(const char *name)
{
    if (!g_emit_symbols) return;
    if (g_fp_n < FUNC_PARAM_CAP) {
        strncpy(g_fp[g_fp_n], name, FUNC_NAME_CAP - 1);
        g_fp[g_fp_n][FUNC_NAME_CAP - 1] = '\0';
        g_fp_n++;
    }
}

void sq_hook_func_def_emit(int line)
{
    int i;
    if (!g_emit_symbols) return;
    if (g_fq_n == 0) return;

    /* last qualifier = key name, everything before = owner chain */
    const char *key = g_fq[g_fq_n - 1];

    printf("{\"e\":\"FUNC_DEF\",\"f\":\"");
    emit_str(g_source_name ? g_source_name : "");
    printf("\",\"l\":%d,\"owner\":\"", line);
    for (i = 0; i < g_fq_n - 1; i++) {
        if (i > 0) putchar('.');
        emit_str(g_fq[i]);
    }
    printf("\",\"n\":\"");
    emit_str(key);
    printf("\",\"p\":[");
    for (i = 0; i < g_fp_n; i++) {
        if (i > 0) putchar(',');
        putchar('"');
        emit_str(g_fp[i]);
        putchar('"');
    }
    puts("]}");
    fflush(stdout);

    g_fq_n = 0;
    g_fp_n = 0;
}

/* sq_hook_func_exp_start — called at the start of FunctionExp (anonymous or
 * slot-assignment forms: X.Y <- function(...), X.Y <- @(...)).
 * Reconstructs owner.key from the last IDENT root + last MEMBER name so the
 * emitted FUNC_DEF carries useful context even without explicit qualifiers. */
void sq_hook_func_exp_start(void)
{
    if (!g_emit_symbols) return;
    g_fq_n = 0;
    g_fp_n = 0;
    if (!g_last_name[0]) return;   /* nothing to work with */

    if (g_last_ident_root[0] && strcmp(g_last_ident_root, g_last_name) != 0) {
        /* Two-part chain: owner.key (e.g. Messages.SetBIM) */
        strncpy(g_fq[0], g_last_ident_root, FUNC_NAME_CAP - 1);
        g_fq[0][FUNC_NAME_CAP - 1] = '\0';
        strncpy(g_fq[1], g_last_name, FUNC_NAME_CAP - 1);
        g_fq[1][FUNC_NAME_CAP - 1] = '\0';
        g_fq_n = 2;
    } else {
        /* Single name: only key known (e.g. local f = function(...)) */
        strncpy(g_fq[0], g_last_name, FUNC_NAME_CAP - 1);
        g_fq[0][FUNC_NAME_CAP - 1] = '\0';
        g_fq_n = 1;
    }
}

/* ── DOC hook ────────────────────────────────────────────────────────────── */

void sq_hook_doc(const char *text, int line)
{
    if (!g_emit_symbols) return;
    emit_header("DOC", line);
    emit_str(text);
    puts("\"}");
    fflush(stdout);
}

/* ── nested-table structure hooks (project-smok deep validation) ─────────── */
void sq_hook_table_open(int line)
{
    if (!g_emit_symbols) return;
    emit_header("TABLE_OPEN", line);
    puts("\"}");
    fflush(stdout);
}

void sq_hook_table_close(void)
{
    if (!g_emit_symbols) return;
    printf("{\"e\":\"TABLE_CLOSE\",\"f\":\"");
    emit_str(g_source_name ? g_source_name : "");
    puts("\"}");
    fflush(stdout);
}

/* A computed key  [expr] = value  — the key is not statically known, so the
 * enclosing table can't be treated as having a complete, known key set. */
void sq_hook_computed_key(int line)
{
    if (!g_emit_symbols) return;
    emit_header("COMPUTED_KEY", line);
    puts("\"}");
    fflush(stdout);
}

/* General newslot (any RHS): captures keys added via scalar/function/array
 * slot-assignments (Owner.Key <- value) so nested tables are seen as complete. */
void sq_hook_newslot(int line)
{
    if (!g_emit_symbols) return;
    if (g_lhs_was_subscript) { g_lhs_was_subscript = 0; return; }
    emit_header("NEWSLOT", line);
    emit_str(g_last_name);
    puts("\"}");
    fflush(stdout);
}
