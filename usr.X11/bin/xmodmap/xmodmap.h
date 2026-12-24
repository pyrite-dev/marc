/*
 * xmodmap - program for loading keymap definitions into server
 *
 * $XConsortium: xmodmap.h,v 1.7 91/07/17 22:26:31 rws Exp $
 *
 * Copyright 1988 Massachusetts Institute of Technology
 *
 * Permission to use, copy, modify, and distribute this software and its
 * documentation for any purpose and without fee is hereby granted, provided
 * that the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the name of M.I.T. not be used in advertising or
 * publicity pertaining to distribution of the software without specific,
 * written prior permission.  M.I.T. makes no representations about the
 * suitability of this software for any purpose.  It is provided "as is"
 * without express or implied warranty.
 *
 * Author:  Jim Fulton, MIT X Consortium
 */

extern char*	ProgramName;
extern Display* dpy;
extern int	min_keycode, max_keycode;
extern Bool	verbose;
extern Bool	dontExecute;
extern char*	inputFilename;
extern int	lineno;
extern int	parse_errors;

union op;

void Exit(int status);
void usage(void);
void grammar_usage(void);
void initialize_map(void);
void process_file(char* filename);
void process_line(char* buffer);
void handle_line(char* line, int len);
void print_opcode(union op* op);
void print_work_queue(void);
int  execute_work_queue(void);
void print_modifier_map(void);
void print_key_table(Bool exprs);
void print_pointer_map(void);

/* exec.c */
int  UpdateModifierMapping(XModifierKeymap* map);
int  AddModifier(XModifierKeymap** mapp, KeyCode keycode, int modifier);
int  RemoveModifier(XModifierKeymap** mapp, KeyCode keycode, int modifier);
int  ClearModifier(XModifierKeymap** mapp, int modifier);
void PrintModifierMapping(XModifierKeymap* map, FILE* fp);
void PrintKeyTable(Bool exprs, FILE* fp);
void PrintPointerMap(FILE* fp);
int  SetPointerMap(unsigned char* map, int n);
