/* rock_find.c - pf_param_find without the registry, which would pull in every instrument. */
#include "host/pf_instrument.h"
#include <string.h>
int pf_param_find(const pf_instrument *in, const char *name) { for (int i = 0; i < in->param_count(); i++) if (!strcmp(in->param_info(i)->name, name)) return i; return -1; }
