#include "semantic.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  SemanticResult *sr;
  int scope_level;
} Analyzer;

static void error(Analyzer *a, int line, const char *msg) {
  if (a->sr->error_count < 64) {
    snprintf(a->sr->errors[a->sr->error_count++], 256, "Line %d: %s", line,
             msg);
  }
}

static void warn(Analyzer *a, int line, const char *msg) {
  if (a->sr->warning_count < 32) {
    snprintf(a->sr->warnings[a->sr->warning_count++], 256, "Line %d: %s", line,
             msg);
  }
}

static int lookup_symbol(Analyzer *a, const char *name) {
  for (int i = a->sr->count - 1; i >= 0; i--) {
    if (strcmp(a->sr->symbols[i].name, name) == 0)
      return i;
  }
  return -1;
}

static int lookup_in_scope(Analyzer *a, const char *name, int scope) {
  for (int i = 0; i < a->sr->count; i++) {
    if (a->sr->symbols[i].scope == scope &&
        strcmp(a->sr->symbols[i].name, name) == 0)
      return i;
  }
  return -1;
}

static void declare(Analyzer *a, const char *name, const char *type, int line) {
  /* Check duplicate in current scope */
  if (lookup_in_scope(a, name, a->scope_level) >= 0) {
    char msg[256];
    snprintf(msg, sizeof(msg), "Duplicate declaration of '%s'", name);
    error(a, line, msg);
    return;
  }
  if (a->sr->count < MAX_SYMBOLS) {
    Symbol *s = &a->sr->symbols[a->sr->count++];
    strncpy(s->name, name, MAX_TOKEN_LEN - 1);
    strncpy(s->type, type, 31);
    s->scope = a->scope_level;
    s->line = line;
  }
}

static void analyze_node(Analyzer *a, ASTNode *node);

static void analyze_children(Analyzer *a, ASTNode *node) {
  for (int i = 0; i < node->child_count; i++)
    analyze_node(a, node->children[i]);
}

static void analyze_node(Analyzer *a, ASTNode *node) {
  if (!node)
    return;

  switch (node->type) {
  case NODE_PROGRAM:
    analyze_children(a, node);
    break;

  case NODE_VAR_DECL:
    declare(a, node->value, node->data_type, node->line);
    /* Check initializer */
    if (node->child_count > 0)
      analyze_node(a, node->children[0]);
    break;

  case NODE_ASSIGN: {
    /* LHS must exist */
    ASTNode *lhs = node->child_count > 0 ? node->children[0] : NULL;
    if (lhs && lhs->type == NODE_IDENTIFIER) {
      if (lookup_symbol(a, lhs->value) < 0) {
        char msg[256];
        snprintf(msg, sizeof(msg), "Undeclared variable '%s'", lhs->value);
        error(a, node->line, msg);
      }
    }
    analyze_children(a, node);
    break;
  }

  case NODE_IDENTIFIER: {
    if (lookup_symbol(a, node->value) < 0) {
      char msg[256];
      snprintf(msg, sizeof(msg), "Undeclared variable '%s'", node->value);
      error(a, node->line, msg);
    }
    break;
  }

  case NODE_IF:
  case NODE_FOR:
    analyze_node(a, node->children[0]); /* condition */
    /* Enter new scope for body */
    a->scope_level++;
    for (int i = 1; i < node->child_count; i++)
      analyze_node(a, node->children[i]);
    /* Remove symbols from inner scope */
    while (a->sr->count > 0 &&
           a->sr->symbols[a->sr->count - 1].scope == a->scope_level)
      a->sr->count--;
    a->scope_level--;
    break;

  case NODE_SWITCH:
    analyze_node(a, node->children[0]); /* expr */
    a->scope_level++;
    for (int i = 1; i < node->child_count; i++)
      analyze_node(a, node->children[i]);
    while (a->sr->count > 0 &&
           a->sr->symbols[a->sr->count - 1].scope == a->scope_level)
      a->sr->count--;
    a->scope_level--;
    break;

  case NODE_BLOCK:
    a->scope_level++;
    analyze_children(a, node);
    while (a->sr->count > 0 &&
           a->sr->symbols[a->sr->count - 1].scope == a->scope_level)
      a->sr->count--;
    a->scope_level--;
    break;

  default:
    analyze_children(a, node);
    break;
  }
}

/* ------------------------------------------------------------------ */
/* JSON table dump                                                       */
/* ------------------------------------------------------------------ */

void semantic_table_json(SemanticResult *sr, char *buf, int *pos, int max) {
#define SEMIT(s)                                                               \
  do {                                                                         \
    int _l = strlen(s);                                                        \
    if (*pos + _l < max) {                                                     \
      memcpy(buf + *pos, s, _l);                                               \
      *pos += _l;                                                              \
    }                                                                          \
  } while (0)
#define SEMITC(c)                                                              \
  do {                                                                         \
    if (*pos < max - 1)                                                        \
      buf[(*pos)++] = (c);                                                     \
  } while (0)
  char tmp[256];
  SEMIT("[");
  /* use saved_count for final symbol count */
  int total = sr->count;
  /* Re-traverse was already done in analyze – sr->count reflects globals only
   * after scope pop */
  /* We rebuild from original saved copy in sr->symbols[0..total-1] */
  for (int i = 0; i < total; i++) {
    if (i > 0)
      SEMIT(",");
    SEMIT("{\"name\":\"");
    SEMIT(sr->symbols[i].name);
    SEMIT("\",\"type\":\"");
    SEMIT(sr->symbols[i].type);
    snprintf(tmp, sizeof(tmp), "\",\"scope\":%d,\"line\":%d}",
             sr->symbols[i].scope, sr->symbols[i].line);
    SEMIT(tmp);
  }
  SEMIT("]");
}

/* ------------------------------------------------------------------ */
/* Public API – re-traverse keeping ALL declared symbols for the table */
/* ------------------------------------------------------------------ */

typedef struct {
  Symbol all[MAX_SYMBOLS];
  int all_count;
  SemanticResult *sr;
  int scope_level;
  int error_count;
  char errors[64][256];
  int warning_count;
  char warnings[32][256];
} FullAnalyzer;

static int fa_lookup_in_scope(FullAnalyzer *fa, const char *name, int scope) {
  for (int i = 0; i < fa->all_count; i++) {
    if (fa->all[i].scope == scope && strcmp(fa->all[i].name, name) == 0)
      return i;
  }
  return -1;
}

static int fa_lookup(FullAnalyzer *fa, const char *name) {
  /* search from end to get innermost */
  for (int i = fa->all_count - 1; i >= 0; i--) {
    if (fa->all[i].scope <= fa->scope_level &&
        strcmp(fa->all[i].name, name) == 0)
      return i;
  }
  return -1;
}

static void fa_declare(FullAnalyzer *fa, const char *name, const char *type,
                       int line) {
  if (fa_lookup_in_scope(fa, name, fa->scope_level) >= 0) {
    if (fa->error_count < 64) {
      snprintf(fa->errors[fa->error_count++], 256,
               "Line %d: Duplicate declaration of '%s'", line, name);
    }
    return;
  }
  if (fa->all_count < MAX_SYMBOLS) {
    Symbol *s = &fa->all[fa->all_count++];
    strncpy(s->name, name, MAX_TOKEN_LEN - 1);
    strncpy(s->type, type, 31);
    s->scope = fa->scope_level;
    s->line = line;
  }
}

static void fa_node(FullAnalyzer *fa, ASTNode *node);

static void fa_children(FullAnalyzer *fa, ASTNode *node) {
  for (int i = 0; i < node->child_count; i++)
    fa_node(fa, node->children[i]);
}

static void fa_node(FullAnalyzer *fa, ASTNode *node) {
  if (!node)
    return;
  switch (node->type) {
  case NODE_VAR_DECL:
    fa_declare(fa, node->value, node->data_type, node->line);
    if (node->child_count > 0)
      fa_node(fa, node->children[0]);
    break;
  case NODE_ASSIGN: {
    ASTNode *lhs = node->child_count > 0 ? node->children[0] : NULL;
    if (lhs && lhs->type == NODE_IDENTIFIER) {
      if (fa_lookup(fa, lhs->value) < 0 && fa->error_count < 64) {
        snprintf(fa->errors[fa->error_count++], 256,
                 "Line %d: Undeclared variable '%s'", node->line, lhs->value);
      }
    }
    fa_children(fa, node);
    break;
  }
  case NODE_IDENTIFIER:
    if (fa_lookup(fa, node->value) < 0 && fa->error_count < 64) {
      snprintf(fa->errors[fa->error_count++], 256,
               "Line %d: Undeclared variable '%s'", node->line, node->value);
    }
    break;
  case NODE_IF:
  case NODE_FOR:
  case NODE_SWITCH:
  case NODE_BLOCK:
    fa->scope_level++;
    fa_children(fa, node);
    fa->scope_level--;
    break;
  default:
    fa_children(fa, node);
    break;
  }
}

SemanticResult analyze(ASTNode *root) {
  FullAnalyzer fa;
  memset(&fa, 0, sizeof(fa));

  fa_node(&fa, root);

  SemanticResult sr;
  memset(&sr, 0, sizeof(sr));
  memcpy(sr.symbols, fa.all, sizeof(Symbol) * fa.all_count);
  sr.count = fa.all_count;
  sr.error_count = fa.error_count;
  sr.warning_count = fa.warning_count;
  memcpy(sr.errors, fa.errors, sizeof(fa.errors));
  memcpy(sr.warnings, fa.warnings, sizeof(fa.warnings));
  return sr;
}
