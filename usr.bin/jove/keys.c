/**************************************************************************
 * This program is Copyright (C) 1986-2002 by Jonathan Payne.  JOVE is    *
 * provided by Jonathan and Jovehacks without charge and without          *
 * warranty.  You may copy, modify, and/or distribute JOVE, provided that *
 * this notice is included in all the source files and documentation.     *
 **************************************************************************/

/* keys.c is derived from keys.txt by setmaps */

/* Only edit keys.txt, not keys.c.
 *
 * keys.txt is processed as text by setmaps.  This means that what follows
 * is a very restricted subset of C.
 *
 * - Lines beginning with "#if", "#else", and "#endif" are understood
 *   to be the parts of conditional compilation.
 *   They will not be recognized if they are "spelled" differently
 *   (say, with whitespace).  Generally, there ought to be the same
 *   number of table entries in each branch of the if.
 *
 * - On a Mac, lines begining with "#MENU" are used to specify that
 *   the table is for a menu.
 *
 * - Lines begining with a tab followed by a " are treated as table entries.
 *
 * - Other lines are passed through, and are assumed to delimit tables.
 *   This means that they must not be within tables.
 */

#include "jove.h"
#include "commands.h"
#include "vars.h"

const struct cmd* cmdidx[IDXSZ] = {
    &commands[0],  /* add-lisp-special */
    &commands[7],  /* backward-character */
    &commands[23], /* c-mode */
    &commands[36], /* date */
    &commands[66], /* edit-word-abbrevs */
    &commands[77], /* fill-comment */
    &commands[92], /* gather-numeric-argument */
    &commands[97], /* handle-tab */
    &commands[98], /* i-search-forward */
    NULL,
    &commands[107], /* kill-next-word */
    &commands[116], /* left-margin-here */
    &commands[123], /* make-buffer-unmodified */
    &commands[125], /* name-kbd-macro */
    &commands[134], /* over-write-mode */
    &commands[135], /* page-next-window */
    &commands[159], /* query-replace-string */
    &commands[162], /* read-only-mode */
    &commands[170], /* save-file */
    &commands[208], /* teach-jove */
    &commands[212], /* unbound */
    &commands[213], /* version */
    &commands[216], /* window-find */
    &commands[223], /* xj-mouse-copy-cut */
    &commands[237], /* yank */
    NULL,
};
const struct variable* varidx[IDXSZ] = {
    &variables[0],  /* abort-char */
    &variables[4],  /* bad-filename-extensions */
    &variables[5],  /* c-argument-indentation */
    &variables[9],  /* dbx-format-string */
    &variables[12], /* error-format-string */
    &variables[15], /* file-creation-mode */
    NULL,
    &variables[17], /* highlight-mark */
    &variables[18], /* interrupt-character */
    &variables[19], /* jove-compiled-with */
    NULL,
    &variables[22], /* left-margin */
    &variables[24], /* mail-check-frequency */
    NULL,
    &variables[32], /* one-key-confirmation */
    &variables[33], /* paragraph-delimiter-pattern */
    NULL,
    &variables[36], /* right-margin */
    &variables[37], /* save-on-exit */
    &variables[50], /* tab-width */
    &variables[53], /* update-time-frequency */
    &variables[55], /* visible-bell */
    &variables[56], /* wrap-process-lines */
    NULL,
    NULL,
    NULL,
};
data_obj* MainKeys[NCHARS] = {
    (data_obj*)&commands[192], /* ^@ set-mark */
    (data_obj*)&commands[16],  /* ^A beginning-of-line */
    (data_obj*)&commands[7],   /* ^B backward-character */
    (data_obj*)NULL,	       /* ^C unbound */
    (data_obj*)&commands[44],  /* ^D delete-next-character */
    (data_obj*)&commands[69],  /* ^E end-of-line */
    (data_obj*)&commands[85],  /* ^F forward-character */
    (data_obj*)NULL,	       /* ^G unbound */
    (data_obj*)&commands[46],  /* ^H delete-previous-character */
    (data_obj*)&commands[97],  /* ^I handle-tab */
    (data_obj*)&commands[128], /* ^J newline-and-indent */
    (data_obj*)&commands[114], /* ^K kill-to-end-of-line */
    (data_obj*)&commands[165], /* ^L redraw-display */
    (data_obj*)&commands[126], /* ^M newline */
    (data_obj*)&commands[130], /* ^N next-line */
    (data_obj*)&commands[127], /* ^O newline-and-backup */
    (data_obj*)&commands[143], /* ^P previous-line */
    (data_obj*)&commands[161], /* ^Q quoted-insert */
    (data_obj*)&commands[177], /* ^R search-reverse */
    (data_obj*)&commands[175], /* ^S search-forward */
    (data_obj*)&commands[210], /* ^T transpose-characters */
    (data_obj*)&commands[92],  /* ^U gather-numeric-argument */
    (data_obj*)&commands[131], /* ^V next-page */
    (data_obj*)&commands[110], /* ^W kill-region */
    (data_obj*)NULL,	       /* ^X unbound */
    (data_obj*)&commands[237], /* ^Y yank */
    (data_obj*)&commands[174], /* ^Z scroll-up */
    (data_obj*)NULL,	       /* ESC unbound */
#ifdef MAC		       /* peculiar cursor key codes */
    (data_obj*)&commands[7],   /* ^\ backward-character */
    (data_obj*)&commands[85],  /* ^] forward-character */
    (data_obj*)&commands[143], /* ^^ previous-line */
    (data_obj*)&commands[130], /* ^_ next-line */
#else
    (data_obj*)&commands[175], /* ^\ search-forward */
    (data_obj*)&commands[83],  /* ^] find-tag-at-point */
    (data_obj*)&commands[161], /* ^^ quoted-insert */
    (data_obj*)NULL,	       /* ^_ unbound */
#endif
    (data_obj*)&commands[190], /*   self-insert */
    (data_obj*)&commands[190], /* ! self-insert */
    (data_obj*)&commands[190], /* " self-insert */
    (data_obj*)&commands[190], /* # self-insert */
    (data_obj*)&commands[190], /* $ self-insert */
    (data_obj*)&commands[190], /* % self-insert */
    (data_obj*)&commands[190], /* & self-insert */
    (data_obj*)&commands[190], /* ' self-insert */
    (data_obj*)&commands[190], /* ( self-insert */
    (data_obj*)&commands[136], /* ) paren-flash */
    (data_obj*)&commands[190], /* * self-insert */
    (data_obj*)&commands[190], /* + self-insert */
    (data_obj*)&commands[190], /* , self-insert */
    (data_obj*)&commands[190], /* - self-insert */
    (data_obj*)&commands[190], /* . self-insert */
    (data_obj*)&commands[190], /* / self-insert */
    (data_obj*)&commands[190], /* 0 self-insert */
    (data_obj*)&commands[190], /* 1 self-insert */
    (data_obj*)&commands[190], /* 2 self-insert */
    (data_obj*)&commands[190], /* 3 self-insert */
    (data_obj*)&commands[190], /* 4 self-insert */
    (data_obj*)&commands[190], /* 5 self-insert */
    (data_obj*)&commands[190], /* 6 self-insert */
    (data_obj*)&commands[190], /* 7 self-insert */
    (data_obj*)&commands[190], /* 8 self-insert */
    (data_obj*)&commands[190], /* 9 self-insert */
    (data_obj*)&commands[190], /* : self-insert */
    (data_obj*)&commands[190], /* ; self-insert */
    (data_obj*)&commands[190], /* < self-insert */
    (data_obj*)&commands[190], /* = self-insert */
    (data_obj*)&commands[190], /* > self-insert */
    (data_obj*)&commands[190], /* ? self-insert */
    (data_obj*)&commands[190], /* @ self-insert */
    (data_obj*)&commands[190], /* A self-insert */
    (data_obj*)&commands[190], /* B self-insert */
    (data_obj*)&commands[190], /* C self-insert */
    (data_obj*)&commands[190], /* D self-insert */
    (data_obj*)&commands[190], /* E self-insert */
    (data_obj*)&commands[190], /* F self-insert */
    (data_obj*)&commands[190], /* G self-insert */
    (data_obj*)&commands[190], /* H self-insert */
    (data_obj*)&commands[190], /* I self-insert */
    (data_obj*)&commands[190], /* J self-insert */
    (data_obj*)&commands[190], /* K self-insert */
    (data_obj*)&commands[190], /* L self-insert */
    (data_obj*)&commands[190], /* M self-insert */
    (data_obj*)&commands[190], /* N self-insert */
    (data_obj*)&commands[190], /* O self-insert */
    (data_obj*)&commands[190], /* P self-insert */
    (data_obj*)&commands[190], /* Q self-insert */
    (data_obj*)&commands[190], /* R self-insert */
    (data_obj*)&commands[190], /* S self-insert */
    (data_obj*)&commands[190], /* T self-insert */
    (data_obj*)&commands[190], /* U self-insert */
    (data_obj*)&commands[190], /* V self-insert */
    (data_obj*)&commands[190], /* W self-insert */
    (data_obj*)&commands[190], /* X self-insert */
    (data_obj*)&commands[190], /* Y self-insert */
    (data_obj*)&commands[190], /* Z self-insert */
    (data_obj*)&commands[190], /* [ self-insert */
    (data_obj*)&commands[190], /* \ self-insert */
    (data_obj*)&commands[136], /* ] paren-flash */
    (data_obj*)&commands[190], /* ^ self-insert */
    (data_obj*)&commands[190], /* _ self-insert */
    (data_obj*)&commands[190], /* ` self-insert */
    (data_obj*)&commands[190], /* a self-insert */
    (data_obj*)&commands[190], /* b self-insert */
    (data_obj*)&commands[190], /* c self-insert */
    (data_obj*)&commands[190], /* d self-insert */
    (data_obj*)&commands[190], /* e self-insert */
    (data_obj*)&commands[190], /* f self-insert */
    (data_obj*)&commands[190], /* g self-insert */
    (data_obj*)&commands[190], /* h self-insert */
    (data_obj*)&commands[190], /* i self-insert */
    (data_obj*)&commands[190], /* j self-insert */
    (data_obj*)&commands[190], /* k self-insert */
    (data_obj*)&commands[190], /* l self-insert */
    (data_obj*)&commands[190], /* m self-insert */
    (data_obj*)&commands[190], /* n self-insert */
    (data_obj*)&commands[190], /* o self-insert */
    (data_obj*)&commands[190], /* p self-insert */
    (data_obj*)&commands[190], /* q self-insert */
    (data_obj*)&commands[190], /* r self-insert */
    (data_obj*)&commands[190], /* s self-insert */
    (data_obj*)&commands[190], /* t self-insert */
    (data_obj*)&commands[190], /* u self-insert */
    (data_obj*)&commands[190], /* v self-insert */
    (data_obj*)&commands[190], /* w self-insert */
    (data_obj*)&commands[190], /* x self-insert */
    (data_obj*)&commands[190], /* y self-insert */
    (data_obj*)&commands[190], /* z self-insert */
    (data_obj*)&commands[190], /* { self-insert */
    (data_obj*)&commands[190], /* | self-insert */
    (data_obj*)&commands[136], /* } paren-flash */
    (data_obj*)&commands[190], /* ~ self-insert */
    (data_obj*)&commands[46],  /* ^? delete-previous-character */
#if NCHARS != 128
    (data_obj*)&commands[190], /* M-^@ self-insert */
    (data_obj*)&commands[190], /* M-^A self-insert */
    (data_obj*)&commands[190], /* M-^B self-insert */
    (data_obj*)&commands[190], /* M-^C self-insert */
    (data_obj*)&commands[190], /* M-^D self-insert */
    (data_obj*)&commands[190], /* M-^E self-insert */
    (data_obj*)&commands[190], /* M-^F self-insert */
    (data_obj*)&commands[190], /* M-^G self-insert */
    (data_obj*)&commands[190], /* M-^H self-insert */
    (data_obj*)&commands[190], /* M-^I self-insert */
    (data_obj*)&commands[190], /* M-^J self-insert */
    (data_obj*)&commands[190], /* M-^K self-insert */
    (data_obj*)&commands[190], /* M-^L self-insert */
    (data_obj*)&commands[190], /* M-^M self-insert */
    (data_obj*)&commands[190], /* M-^N self-insert */
    (data_obj*)&commands[190], /* M-^O self-insert */
    (data_obj*)&commands[190], /* M-^P self-insert */
    (data_obj*)&commands[190], /* M-^Q self-insert */
    (data_obj*)&commands[190], /* M-^R self-insert */
    (data_obj*)&commands[190], /* M-^S self-insert */
    (data_obj*)&commands[190], /* M-^T self-insert */
    (data_obj*)&commands[190], /* M-^U self-insert */
    (data_obj*)&commands[190], /* M-^V self-insert */
    (data_obj*)&commands[190], /* M-^W self-insert */
    (data_obj*)&commands[190], /* M-^X self-insert */
    (data_obj*)&commands[190], /* M-^Y self-insert */
    (data_obj*)&commands[190], /* M-^Z self-insert */
    (data_obj*)&commands[190], /* M-ESC self-insert */
    (data_obj*)&commands[190], /* M-^\ self-insert */
    (data_obj*)&commands[190], /* M-^] self-insert */
    (data_obj*)&commands[190], /* M-^^ self-insert */
    (data_obj*)&commands[190], /* M-^_ self-insert */
    (data_obj*)&commands[190], /* M-  self-insert */
    (data_obj*)&commands[190], /* M-! self-insert */
    (data_obj*)&commands[190], /* M-" self-insert */
    (data_obj*)&commands[190], /* M-# self-insert */
    (data_obj*)&commands[190], /* M-$ self-insert */
    (data_obj*)&commands[190], /* M-% self-insert */
    (data_obj*)&commands[190], /* M-& self-insert */
    (data_obj*)&commands[190], /* M-' self-insert */
    (data_obj*)&commands[190], /* M-( self-insert */
    (data_obj*)&commands[190], /* M-) self-insert */
    (data_obj*)&commands[190], /* M-* self-insert */
    (data_obj*)&commands[190], /* M-+ self-insert */
    (data_obj*)&commands[190], /* M-, self-insert */
    (data_obj*)&commands[190], /* M-- self-insert */
    (data_obj*)&commands[190], /* M-. self-insert */
    (data_obj*)&commands[190], /* M-/ self-insert */
    (data_obj*)&commands[190], /* M-0 self-insert */
    (data_obj*)&commands[190], /* M-1 self-insert */
    (data_obj*)&commands[190], /* M-2 self-insert */
    (data_obj*)&commands[190], /* M-3 self-insert */
    (data_obj*)&commands[190], /* M-4 self-insert */
    (data_obj*)&commands[190], /* M-5 self-insert */
    (data_obj*)&commands[190], /* M-6 self-insert */
    (data_obj*)&commands[190], /* M-7 self-insert */
    (data_obj*)&commands[190], /* M-8 self-insert */
    (data_obj*)&commands[190], /* M-9 self-insert */
    (data_obj*)&commands[190], /* M-: self-insert */
    (data_obj*)&commands[190], /* M-; self-insert */
    (data_obj*)&commands[190], /* M-< self-insert */
    (data_obj*)&commands[190], /* M-= self-insert */
    (data_obj*)&commands[190], /* M-> self-insert */
    (data_obj*)&commands[190], /* M-? self-insert */
    (data_obj*)&commands[190], /* M-@ self-insert */
    (data_obj*)&commands[190], /* M-A self-insert */
    (data_obj*)&commands[190], /* M-B self-insert */
    (data_obj*)&commands[190], /* M-C self-insert */
    (data_obj*)&commands[190], /* M-D self-insert */
    (data_obj*)&commands[190], /* M-E self-insert */
    (data_obj*)&commands[190], /* M-F self-insert */
    (data_obj*)&commands[190], /* M-G self-insert */
    (data_obj*)&commands[190], /* M-H self-insert */
    (data_obj*)&commands[190], /* M-I self-insert */
    (data_obj*)&commands[190], /* M-J self-insert */
    (data_obj*)&commands[190], /* M-K self-insert */
    (data_obj*)&commands[190], /* M-L self-insert */
    (data_obj*)&commands[190], /* M-M self-insert */
    (data_obj*)&commands[190], /* M-N self-insert */
    (data_obj*)&commands[190], /* M-O self-insert */
    (data_obj*)&commands[190], /* M-P self-insert */
    (data_obj*)&commands[190], /* M-Q self-insert */
    (data_obj*)&commands[190], /* M-R self-insert */
    (data_obj*)&commands[190], /* M-S self-insert */
    (data_obj*)&commands[190], /* M-T self-insert */
    (data_obj*)&commands[190], /* M-U self-insert */
    (data_obj*)&commands[190], /* M-V self-insert */
    (data_obj*)&commands[190], /* M-W self-insert */
    (data_obj*)&commands[190], /* M-X self-insert */
    (data_obj*)&commands[190], /* M-Y self-insert */
    (data_obj*)&commands[190], /* M-Z self-insert */
    (data_obj*)&commands[190], /* M-[ self-insert */
    (data_obj*)&commands[190], /* M-\ self-insert */
    (data_obj*)&commands[190], /* M-] self-insert */
    (data_obj*)&commands[190], /* M-^ self-insert */
    (data_obj*)&commands[190], /* M-_ self-insert */
    (data_obj*)&commands[190], /* M-` self-insert */
    (data_obj*)&commands[190], /* M-a self-insert */
    (data_obj*)&commands[190], /* M-b self-insert */
    (data_obj*)&commands[190], /* M-c self-insert */
    (data_obj*)&commands[190], /* M-d self-insert */
    (data_obj*)&commands[190], /* M-e self-insert */
    (data_obj*)&commands[190], /* M-f self-insert */
    (data_obj*)&commands[190], /* M-g self-insert */
    (data_obj*)&commands[190], /* M-h self-insert */
    (data_obj*)&commands[190], /* M-i self-insert */
    (data_obj*)&commands[190], /* M-j self-insert */
    (data_obj*)&commands[190], /* M-k self-insert */
    (data_obj*)&commands[190], /* M-l self-insert */
    (data_obj*)&commands[190], /* M-m self-insert */
    (data_obj*)&commands[190], /* M-n self-insert */
    (data_obj*)&commands[190], /* M-o self-insert */
    (data_obj*)&commands[190], /* M-p self-insert */
    (data_obj*)&commands[190], /* M-q self-insert */
    (data_obj*)&commands[190], /* M-r self-insert */
    (data_obj*)&commands[190], /* M-s self-insert */
    (data_obj*)&commands[190], /* M-t self-insert */
    (data_obj*)&commands[190], /* M-u self-insert */
    (data_obj*)&commands[190], /* M-v self-insert */
    (data_obj*)&commands[190], /* M-w self-insert */
    (data_obj*)&commands[190], /* M-x self-insert */
    (data_obj*)&commands[190], /* M-y self-insert */
    (data_obj*)&commands[190], /* M-z self-insert */
    (data_obj*)&commands[190], /* M-{ self-insert */
    (data_obj*)&commands[190], /* M-| self-insert */
    (data_obj*)&commands[190], /* M-} self-insert */
    (data_obj*)&commands[190], /* M-~ self-insert */
#ifdef PCNONASCII
    (data_obj*)NULL, /* M-^? unbound */
#else
    (data_obj*)&commands[190], /* M-^? self-insert */
#endif
#endif /* NCHARS != 128 */
};

data_obj* EscKeys[NCHARS] = {
    (data_obj*)&commands[192], /* ^@ set-mark */
    (data_obj*)NULL,	       /* ^A unbound */
    (data_obj*)&commands[10],  /* ^B backward-s-expression */
    (data_obj*)NULL,	       /* ^C unbound */
    (data_obj*)&commands[65],  /* ^D down-list */
    (data_obj*)NULL,	       /* ^E unbound */
    (data_obj*)&commands[88],  /* ^F forward-s-expression */
    (data_obj*)NULL,	       /* ^G unbound */
    (data_obj*)NULL,	       /* ^H unbound */
    (data_obj*)NULL,	       /* ^I unbound */
    (data_obj*)NULL,	       /* ^J unbound */
    (data_obj*)&commands[111], /* ^K kill-s-expression */
    (data_obj*)&commands[32],  /* ^L clear-and-redraw */
    (data_obj*)NULL,	       /* ^M unbound */
    (data_obj*)&commands[86],  /* ^N forward-list */
    (data_obj*)NULL,	       /* ^O unbound */
    (data_obj*)&commands[8],   /* ^P backward-list */
    (data_obj*)NULL,	       /* ^Q unbound */
    (data_obj*)NULL,	       /* ^R unbound */
    (data_obj*)NULL,	       /* ^S unbound */
    (data_obj*)NULL,	       /* ^T unbound */
    (data_obj*)&commands[12],  /* ^U backward-up-list */
    (data_obj*)&commands[135], /* ^V page-next-window */
    (data_obj*)NULL,	       /* ^W unbound */
    (data_obj*)NULL,	       /* ^X unbound */
    (data_obj*)NULL,	       /* ^Y unbound */
    (data_obj*)NULL,	       /* ^Z unbound */
    (data_obj*)NULL,	       /* ESC unbound */
    (data_obj*)NULL,	       /* ^\ unbound */
    (data_obj*)NULL,	       /* ^] unbound */
    (data_obj*)NULL,	       /* ^^ unbound */
    (data_obj*)NULL,	       /* ^_ unbound */
    (data_obj*)NULL,	       /*   unbound */
    (data_obj*)NULL,	       /* ! unbound */
    (data_obj*)NULL,	       /* " unbound */
    (data_obj*)NULL,	       /* # unbound */
    (data_obj*)NULL,	       /* $ unbound */
    (data_obj*)NULL,	       /* % unbound */
    (data_obj*)NULL,	       /* & unbound */
    (data_obj*)NULL,	       /* ' unbound */
    (data_obj*)NULL,	       /* ( unbound */
    (data_obj*)NULL,	       /* ) unbound */
    (data_obj*)NULL,	       /* * unbound */
    (data_obj*)NULL,	       /* + unbound */
    (data_obj*)&commands[17],  /* , beginning-of-window */
    (data_obj*)&commands[63],  /* - digit-minus */
    (data_obj*)&commands[70],  /* . end-of-window */
    (data_obj*)NULL,	       /* / unbound */
    (data_obj*)&commands[52],  /* 0 digit */
    (data_obj*)&commands[52],  /* 1 digit */
    (data_obj*)&commands[52],  /* 2 digit */
    (data_obj*)&commands[52],  /* 3 digit */
    (data_obj*)&commands[52],  /* 4 digit */
    (data_obj*)&commands[52],  /* 5 digit */
    (data_obj*)&commands[52],  /* 6 digit */
    (data_obj*)&commands[52],  /* 7 digit */
    (data_obj*)&commands[52],  /* 8 digit */
    (data_obj*)&commands[52],  /* 9 digit */
    (data_obj*)NULL,	       /* : unbound */
    (data_obj*)NULL,	       /* ; unbound */
    (data_obj*)&commands[15],  /* < beginning-of-file */
    (data_obj*)NULL,	       /* = unbound */
    (data_obj*)&commands[68],  /* > end-of-file */
    (data_obj*)&commands[49],  /* ? describe-command */
    (data_obj*)NULL,	       /* @ unbound */
    (data_obj*)&commands[11],  /* A backward-sentence */
    (data_obj*)&commands[13],  /* B backward-word */
    (data_obj*)&commands[27],  /* C case-word-capitalize */
    (data_obj*)&commands[107], /* D kill-next-word */
    (data_obj*)&commands[89],  /* E forward-sentence */
    (data_obj*)&commands[90],  /* F forward-word */
    (data_obj*)&commands[93],  /* G goto-line */
    (data_obj*)NULL,	       /* H unbound */
    (data_obj*)&commands[124], /* I make-macro-interactive */
    (data_obj*)&commands[78],  /* J fill-paragraph */
    (data_obj*)&commands[115], /* K kill-to-end-of-sentence */
    (data_obj*)&commands[28],  /* L case-word-lower */
    (data_obj*)&commands[84],  /* M first-non-blank */
    (data_obj*)NULL,	       /* N unbound */
    (data_obj*)NULL,	       /* O unbound */
    (data_obj*)NULL,	       /* P unbound */
    (data_obj*)&commands[159], /* Q query-replace-string */
    (data_obj*)&commands[168], /* R replace-string */
#ifdef JOB_CONTROL
    (data_obj*)&commands[139], /* S pause-jove */
#else
    (data_obj*)NULL, /* S unbound */
#endif
    (data_obj*)NULL,	       /* T unbound */
    (data_obj*)&commands[29],  /* U case-word-upper */
    (data_obj*)&commands[144], /* V previous-page */
    (data_obj*)&commands[34],  /* W copy-region */
    (data_obj*)&commands[75],  /* X execute-named-command */
    (data_obj*)&commands[238], /* Y yank-pop */
    (data_obj*)&commands[171], /* Z scroll-down */
    (data_obj*)&commands[9],   /* [ backward-paragraph */
    (data_obj*)&commands[47],  /* \ delete-white-space */
    (data_obj*)&commands[87],  /* ] forward-paragraph */
    (data_obj*)NULL,	       /* ^ unbound */
    (data_obj*)NULL,	       /* _ unbound */
    (data_obj*)NULL,	       /* ` unbound */
    (data_obj*)&commands[11],  /* a backward-sentence */
    (data_obj*)&commands[13],  /* b backward-word */
    (data_obj*)&commands[27],  /* c case-word-capitalize */
    (data_obj*)&commands[107], /* d kill-next-word */
    (data_obj*)&commands[89],  /* e forward-sentence */
    (data_obj*)&commands[90],  /* f forward-word */
    (data_obj*)&commands[93],  /* g goto-line */
    (data_obj*)NULL,	       /* h unbound */
    (data_obj*)&commands[124], /* i make-macro-interactive */
    (data_obj*)&commands[78],  /* j fill-paragraph */
    (data_obj*)&commands[115], /* k kill-to-end-of-sentence */
    (data_obj*)&commands[28],  /* l case-word-lower */
    (data_obj*)&commands[84],  /* m first-non-blank */
    (data_obj*)NULL,	       /* n unbound */
    (data_obj*)NULL,	       /* o unbound */
    (data_obj*)NULL,	       /* p unbound */
    (data_obj*)&commands[159], /* q query-replace-string */
    (data_obj*)&commands[168], /* r replace-string */
#ifdef JOB_CONTROL
    (data_obj*)&commands[139], /* s pause-jove */
#else
    (data_obj*)NULL, /* s unbound */
#endif
    (data_obj*)NULL,	       /* t unbound */
    (data_obj*)&commands[29],  /* u case-word-upper */
    (data_obj*)&commands[144], /* v previous-page */
    (data_obj*)&commands[34],  /* w copy-region */
    (data_obj*)&commands[75],  /* x execute-named-command */
    (data_obj*)&commands[238], /* y yank-pop */
    (data_obj*)&commands[171], /* z scroll-down */
    (data_obj*)NULL,	       /* { unbound */
    (data_obj*)NULL,	       /* | unbound */
    (data_obj*)NULL,	       /* } unbound */
    (data_obj*)&commands[123], /* ~ make-buffer-unmodified */
    (data_obj*)&commands[108], /* ^? kill-previous-word */
#if NCHARS != 128
    (data_obj*)NULL, /* M-^@ unbound */
    (data_obj*)NULL, /* M-^A unbound */
    (data_obj*)NULL, /* M-^B unbound */
    (data_obj*)NULL, /* M-^C unbound */
    (data_obj*)NULL, /* M-^D unbound */
    (data_obj*)NULL, /* M-^E unbound */
    (data_obj*)NULL, /* M-^F unbound */
    (data_obj*)NULL, /* M-^G unbound */
    (data_obj*)NULL, /* M-^H unbound */
    (data_obj*)NULL, /* M-^I unbound */
    (data_obj*)NULL, /* M-^J unbound */
    (data_obj*)NULL, /* M-^K unbound */
    (data_obj*)NULL, /* M-^L unbound */
    (data_obj*)NULL, /* M-^M unbound */
    (data_obj*)NULL, /* M-^N unbound */
    (data_obj*)NULL, /* M-^O unbound */
    (data_obj*)NULL, /* M-^P unbound */
    (data_obj*)NULL, /* M-^Q unbound */
    (data_obj*)NULL, /* M-^R unbound */
    (data_obj*)NULL, /* M-^S unbound */
    (data_obj*)NULL, /* M-^T unbound */
    (data_obj*)NULL, /* M-^U unbound */
    (data_obj*)NULL, /* M-^V unbound */
    (data_obj*)NULL, /* M-^W unbound */
    (data_obj*)NULL, /* M-^X unbound */
    (data_obj*)NULL, /* M-^Y unbound */
    (data_obj*)NULL, /* M-^Z unbound */
    (data_obj*)NULL, /* M-ESC unbound */
    (data_obj*)NULL, /* M-^\ unbound */
    (data_obj*)NULL, /* M-^] unbound */
    (data_obj*)NULL, /* M-^^ unbound */
    (data_obj*)NULL, /* M-^_ unbound */
    (data_obj*)NULL, /* M-  unbound */
    (data_obj*)NULL, /* M-! unbound */
    (data_obj*)NULL, /* M-" unbound */
    (data_obj*)NULL, /* M-# unbound */
    (data_obj*)NULL, /* M-$ unbound */
    (data_obj*)NULL, /* M-% unbound */
    (data_obj*)NULL, /* M-& unbound */
    (data_obj*)NULL, /* M-' unbound */
    (data_obj*)NULL, /* M-( unbound */
    (data_obj*)NULL, /* M-) unbound */
    (data_obj*)NULL, /* M-* unbound */
    (data_obj*)NULL, /* M-+ unbound */
    (data_obj*)NULL, /* M-, unbound */
    (data_obj*)NULL, /* M-- unbound */
    (data_obj*)NULL, /* M-. unbound */
    (data_obj*)NULL, /* M-/ unbound */
    (data_obj*)NULL, /* M-0 unbound */
    (data_obj*)NULL, /* M-1 unbound */
    (data_obj*)NULL, /* M-2 unbound */
    (data_obj*)NULL, /* M-3 unbound */
    (data_obj*)NULL, /* M-4 unbound */
    (data_obj*)NULL, /* M-5 unbound */
    (data_obj*)NULL, /* M-6 unbound */
    (data_obj*)NULL, /* M-7 unbound */
    (data_obj*)NULL, /* M-8 unbound */
    (data_obj*)NULL, /* M-9 unbound */
    (data_obj*)NULL, /* M-: unbound */
    (data_obj*)NULL, /* M-; unbound */
    (data_obj*)NULL, /* M-< unbound */
    (data_obj*)NULL, /* M-= unbound */
    (data_obj*)NULL, /* M-> unbound */
    (data_obj*)NULL, /* M-? unbound */
    (data_obj*)NULL, /* M-@ unbound */
    (data_obj*)NULL, /* M-A unbound */
    (data_obj*)NULL, /* M-B unbound */
    (data_obj*)NULL, /* M-C unbound */
    (data_obj*)NULL, /* M-D unbound */
    (data_obj*)NULL, /* M-E unbound */
    (data_obj*)NULL, /* M-F unbound */
    (data_obj*)NULL, /* M-G unbound */
    (data_obj*)NULL, /* M-H unbound */
    (data_obj*)NULL, /* M-I unbound */
    (data_obj*)NULL, /* M-J unbound */
    (data_obj*)NULL, /* M-K unbound */
    (data_obj*)NULL, /* M-L unbound */
    (data_obj*)NULL, /* M-M unbound */
    (data_obj*)NULL, /* M-N unbound */
    (data_obj*)NULL, /* M-O unbound */
    (data_obj*)NULL, /* M-P unbound */
    (data_obj*)NULL, /* M-Q unbound */
    (data_obj*)NULL, /* M-R unbound */
    (data_obj*)NULL, /* M-S unbound */
    (data_obj*)NULL, /* M-T unbound */
    (data_obj*)NULL, /* M-U unbound */
    (data_obj*)NULL, /* M-V unbound */
    (data_obj*)NULL, /* M-W unbound */
    (data_obj*)NULL, /* M-X unbound */
    (data_obj*)NULL, /* M-Y unbound */
    (data_obj*)NULL, /* M-Z unbound */
    (data_obj*)NULL, /* M-[ unbound */
    (data_obj*)NULL, /* M-\ unbound */
    (data_obj*)NULL, /* M-] unbound */
    (data_obj*)NULL, /* M-^ unbound */
    (data_obj*)NULL, /* M-_ unbound */
    (data_obj*)NULL, /* M-` unbound */
    (data_obj*)NULL, /* M-a unbound */
    (data_obj*)NULL, /* M-b unbound */
    (data_obj*)NULL, /* M-c unbound */
    (data_obj*)NULL, /* M-d unbound */
    (data_obj*)NULL, /* M-e unbound */
    (data_obj*)NULL, /* M-f unbound */
    (data_obj*)NULL, /* M-g unbound */
    (data_obj*)NULL, /* M-h unbound */
    (data_obj*)NULL, /* M-i unbound */
    (data_obj*)NULL, /* M-j unbound */
    (data_obj*)NULL, /* M-k unbound */
    (data_obj*)NULL, /* M-l unbound */
    (data_obj*)NULL, /* M-m unbound */
    (data_obj*)NULL, /* M-n unbound */
    (data_obj*)NULL, /* M-o unbound */
    (data_obj*)NULL, /* M-p unbound */
    (data_obj*)NULL, /* M-q unbound */
    (data_obj*)NULL, /* M-r unbound */
    (data_obj*)NULL, /* M-s unbound */
    (data_obj*)NULL, /* M-t unbound */
    (data_obj*)NULL, /* M-u unbound */
    (data_obj*)NULL, /* M-v unbound */
    (data_obj*)NULL, /* M-w unbound */
    (data_obj*)NULL, /* M-x unbound */
    (data_obj*)NULL, /* M-y unbound */
    (data_obj*)NULL, /* M-z unbound */
    (data_obj*)NULL, /* M-{ unbound */
    (data_obj*)NULL, /* M-| unbound */
    (data_obj*)NULL, /* M-} unbound */
    (data_obj*)NULL, /* M-~ unbound */
    (data_obj*)NULL, /* M-^? unbound */
#endif		     /* NCHARS != 128 */
};

data_obj* CtlxKeys[NCHARS] = {
    (data_obj*)NULL,	       /* ^@ unbound */
    (data_obj*)NULL,	       /* ^A unbound */
    (data_obj*)&commands[118], /* ^B list-buffers */
    (data_obj*)&commands[76],  /* ^C exit-jove */
    (data_obj*)NULL,	       /* ^D unbound */
#ifdef SUBSHELL
    (data_obj*)&commands[33], /* ^E compile-it */
#else
    (data_obj*)NULL, /* ^E unbound */
#endif
    (data_obj*)&commands[81],  /* ^F find-file */
    (data_obj*)NULL,	       /* ^G unbound */
    (data_obj*)NULL,	       /* ^H unbound */
    (data_obj*)&commands[101], /* ^I insert-file */
    (data_obj*)NULL,	       /* ^J unbound */
    (data_obj*)NULL,	       /* ^K unbound */
    (data_obj*)NULL,	       /* ^L unbound */
    (data_obj*)&commands[220], /* ^M write-modified-files */
    (data_obj*)&commands[129], /* ^N next-error */
    (data_obj*)&commands[41],  /* ^O delete-blank-lines */
    (data_obj*)&commands[142], /* ^P previous-error */
    (data_obj*)NULL,	       /* ^Q unbound */
    (data_obj*)&commands[215], /* ^R visit-file */
    (data_obj*)&commands[170], /* ^S save-file */
    (data_obj*)&commands[211], /* ^T transpose-lines */
    (data_obj*)NULL,	       /* ^U unbound */
    (data_obj*)&commands[215], /* ^V visit-file */
    (data_obj*)&commands[218], /* ^W write-file */
    (data_obj*)&commands[72],  /* ^X exchange-point-and-mark */
    (data_obj*)NULL,	       /* ^Y unbound */
    (data_obj*)NULL,	       /* ^Z unbound */
    (data_obj*)NULL,	       /* ESC unbound */
    (data_obj*)&commands[170], /* ^\ save-file */
    (data_obj*)NULL,	       /* ^] unbound */
    (data_obj*)NULL,	       /* ^^ unbound */
    (data_obj*)NULL,	       /* ^_ unbound */
    (data_obj*)NULL,	       /*   unbound */
#ifdef SUBSHELL
    (data_obj*)&commands[194], /* ! shell-command */
#else
    (data_obj*)NULL, /* ! unbound */
#endif
    (data_obj*)NULL,	       /* " unbound */
    (data_obj*)NULL,	       /* # unbound */
    (data_obj*)NULL,	       /* $ unbound */
    (data_obj*)NULL,	       /* % unbound */
    (data_obj*)NULL,	       /* & unbound */
    (data_obj*)NULL,	       /* ' unbound */
    (data_obj*)&commands[14],  /* ( begin-kbd-macro */
    (data_obj*)&commands[67],  /* ) end-kbd-macro */
    (data_obj*)NULL,	       /* * unbound */
    (data_obj*)NULL,	       /* + unbound */
    (data_obj*)NULL,	       /* , unbound */
    (data_obj*)NULL,	       /* - unbound */
    (data_obj*)NULL,	       /* . unbound */
    (data_obj*)NULL,	       /* / unbound */
    (data_obj*)NULL,	       /* 0 unbound */
    (data_obj*)&commands[45],  /* 1 delete-other-windows */
    (data_obj*)&commands[204], /* 2 split-current-window */
    (data_obj*)NULL,	       /* 3 unbound */
    (data_obj*)&commands[216], /* 4 window-find */
    (data_obj*)NULL,	       /* 5 unbound */
    (data_obj*)NULL,	       /* 6 unbound */
    (data_obj*)NULL,	       /* 7 unbound */
    (data_obj*)NULL,	       /* 8 unbound */
    (data_obj*)NULL,	       /* 9 unbound */
    (data_obj*)NULL,	       /* : unbound */
    (data_obj*)NULL,	       /* ; unbound */
    (data_obj*)NULL,	       /* < unbound */
    (data_obj*)NULL,	       /* = unbound */
    (data_obj*)NULL,	       /* > unbound */
    (data_obj*)&commands[50],  /* ? describe-key */
    (data_obj*)NULL,	       /* @ unbound */
    (data_obj*)NULL,	       /* A unbound */
    (data_obj*)&commands[179], /* B select-buffer */
    (data_obj*)NULL,	       /* C unbound */
    (data_obj*)&commands[43],  /* D delete-current-window */
    (data_obj*)&commands[73],  /* E execute-kbd-macro */
    (data_obj*)NULL,	       /* F unbound */
    (data_obj*)NULL,	       /* G unbound */
    (data_obj*)NULL,	       /* H unbound */
    (data_obj*)NULL,	       /* I unbound */
    (data_obj*)NULL,	       /* J unbound */
    (data_obj*)&commands[42],  /* K delete-buffer */
    (data_obj*)NULL,	       /* L unbound */
    (data_obj*)NULL,	       /* M unbound */
    (data_obj*)&commands[132], /* N next-window */
    (data_obj*)&commands[145], /* O previous-window */
    (data_obj*)&commands[145], /* P previous-window */
    (data_obj*)NULL,	       /* Q unbound */
    (data_obj*)NULL,	       /* R unbound */
    (data_obj*)&commands[170], /* S save-file */
    (data_obj*)&commands[82],  /* T find-tag */
    (data_obj*)NULL,	       /* U unbound */
    (data_obj*)NULL,	       /* V unbound */
    (data_obj*)NULL,	       /* W unbound */
    (data_obj*)NULL,	       /* X unbound */
    (data_obj*)NULL,	       /* Y unbound */
    (data_obj*)NULL,	       /* Z unbound */
    (data_obj*)NULL,	       /* [ unbound */
    (data_obj*)NULL,	       /* \ unbound */
    (data_obj*)NULL,	       /* ] unbound */
    (data_obj*)&commands[96],  /* ^ grow-window */
    (data_obj*)NULL,	       /* _ unbound */
    (data_obj*)NULL,	       /* ` unbound */
    (data_obj*)NULL,	       /* a unbound */
    (data_obj*)&commands[179], /* b select-buffer */
    (data_obj*)NULL,	       /* c unbound */
    (data_obj*)&commands[43],  /* d delete-current-window */
    (data_obj*)&commands[73],  /* e execute-kbd-macro */
    (data_obj*)NULL,	       /* f unbound */
    (data_obj*)NULL,	       /* g unbound */
    (data_obj*)NULL,	       /* h unbound */
    (data_obj*)NULL,	       /* i unbound */
    (data_obj*)NULL,	       /* j unbound */
    (data_obj*)&commands[42],  /* k delete-buffer */
    (data_obj*)NULL,	       /* l unbound */
    (data_obj*)NULL,	       /* m unbound */
    (data_obj*)&commands[132], /* n next-window */
    (data_obj*)&commands[145], /* o previous-window */
    (data_obj*)&commands[145], /* p previous-window */
    (data_obj*)NULL,	       /* q unbound */
    (data_obj*)NULL,	       /* r unbound */
    (data_obj*)&commands[170], /* s save-file */
    (data_obj*)&commands[82],  /* t find-tag */
    (data_obj*)NULL,	       /* u unbound */
    (data_obj*)NULL,	       /* v unbound */
    (data_obj*)NULL,	       /* w unbound */
    (data_obj*)NULL,	       /* x unbound */
    (data_obj*)NULL,	       /* y unbound */
    (data_obj*)NULL,	       /* z unbound */
    (data_obj*)NULL,	       /* { unbound */
    (data_obj*)NULL,	       /* | unbound */
    (data_obj*)NULL,	       /* } unbound */
    (data_obj*)NULL,	       /* ~ unbound */
    (data_obj*)&commands[113], /* ^? kill-to-beginning-of-sentence */
#if NCHARS != 128
    (data_obj*)NULL, /* M-^@ unbound */
    (data_obj*)NULL, /* M-^A unbound */
    (data_obj*)NULL, /* M-^B unbound */
    (data_obj*)NULL, /* M-^C unbound */
    (data_obj*)NULL, /* M-^D unbound */
    (data_obj*)NULL, /* M-^E unbound */
    (data_obj*)NULL, /* M-^F unbound */
    (data_obj*)NULL, /* M-^G unbound */
    (data_obj*)NULL, /* M-^H unbound */
    (data_obj*)NULL, /* M-^I unbound */
    (data_obj*)NULL, /* M-^J unbound */
    (data_obj*)NULL, /* M-^K unbound */
    (data_obj*)NULL, /* M-^L unbound */
    (data_obj*)NULL, /* M-^M unbound */
    (data_obj*)NULL, /* M-^N unbound */
    (data_obj*)NULL, /* M-^O unbound */
    (data_obj*)NULL, /* M-^P unbound */
    (data_obj*)NULL, /* M-^Q unbound */
    (data_obj*)NULL, /* M-^R unbound */
    (data_obj*)NULL, /* M-^S unbound */
    (data_obj*)NULL, /* M-^T unbound */
    (data_obj*)NULL, /* M-^U unbound */
    (data_obj*)NULL, /* M-^V unbound */
    (data_obj*)NULL, /* M-^W unbound */
    (data_obj*)NULL, /* M-^X unbound */
    (data_obj*)NULL, /* M-^Y unbound */
    (data_obj*)NULL, /* M-^Z unbound */
    (data_obj*)NULL, /* M-ESC unbound */
    (data_obj*)NULL, /* M-^\ unbound */
    (data_obj*)NULL, /* M-^] unbound */
    (data_obj*)NULL, /* M-^^ unbound */
    (data_obj*)NULL, /* M-^_ unbound */
    (data_obj*)NULL, /* M-  unbound */
    (data_obj*)NULL, /* M-! unbound */
    (data_obj*)NULL, /* M-" unbound */
    (data_obj*)NULL, /* M-# unbound */
    (data_obj*)NULL, /* M-$ unbound */
    (data_obj*)NULL, /* M-% unbound */
    (data_obj*)NULL, /* M-& unbound */
    (data_obj*)NULL, /* M-' unbound */
    (data_obj*)NULL, /* M-( unbound */
    (data_obj*)NULL, /* M-) unbound */
    (data_obj*)NULL, /* M-* unbound */
    (data_obj*)NULL, /* M-+ unbound */
    (data_obj*)NULL, /* M-, unbound */
    (data_obj*)NULL, /* M-- unbound */
    (data_obj*)NULL, /* M-. unbound */
    (data_obj*)NULL, /* M-/ unbound */
    (data_obj*)NULL, /* M-0 unbound */
    (data_obj*)NULL, /* M-1 unbound */
    (data_obj*)NULL, /* M-2 unbound */
    (data_obj*)NULL, /* M-3 unbound */
    (data_obj*)NULL, /* M-4 unbound */
    (data_obj*)NULL, /* M-5 unbound */
    (data_obj*)NULL, /* M-6 unbound */
    (data_obj*)NULL, /* M-7 unbound */
    (data_obj*)NULL, /* M-8 unbound */
    (data_obj*)NULL, /* M-9 unbound */
    (data_obj*)NULL, /* M-: unbound */
    (data_obj*)NULL, /* M-; unbound */
    (data_obj*)NULL, /* M-< unbound */
    (data_obj*)NULL, /* M-= unbound */
    (data_obj*)NULL, /* M-> unbound */
    (data_obj*)NULL, /* M-? unbound */
    (data_obj*)NULL, /* M-@ unbound */
    (data_obj*)NULL, /* M-A unbound */
    (data_obj*)NULL, /* M-B unbound */
    (data_obj*)NULL, /* M-C unbound */
    (data_obj*)NULL, /* M-D unbound */
    (data_obj*)NULL, /* M-E unbound */
    (data_obj*)NULL, /* M-F unbound */
    (data_obj*)NULL, /* M-G unbound */
    (data_obj*)NULL, /* M-H unbound */
    (data_obj*)NULL, /* M-I unbound */
    (data_obj*)NULL, /* M-J unbound */
    (data_obj*)NULL, /* M-K unbound */
    (data_obj*)NULL, /* M-L unbound */
    (data_obj*)NULL, /* M-M unbound */
    (data_obj*)NULL, /* M-N unbound */
    (data_obj*)NULL, /* M-O unbound */
    (data_obj*)NULL, /* M-P unbound */
    (data_obj*)NULL, /* M-Q unbound */
    (data_obj*)NULL, /* M-R unbound */
    (data_obj*)NULL, /* M-S unbound */
    (data_obj*)NULL, /* M-T unbound */
    (data_obj*)NULL, /* M-U unbound */
    (data_obj*)NULL, /* M-V unbound */
    (data_obj*)NULL, /* M-W unbound */
    (data_obj*)NULL, /* M-X unbound */
    (data_obj*)NULL, /* M-Y unbound */
    (data_obj*)NULL, /* M-Z unbound */
    (data_obj*)NULL, /* M-[ unbound */
    (data_obj*)NULL, /* M-\ unbound */
    (data_obj*)NULL, /* M-] unbound */
    (data_obj*)NULL, /* M-^ unbound */
    (data_obj*)NULL, /* M-_ unbound */
    (data_obj*)NULL, /* M-` unbound */
    (data_obj*)NULL, /* M-a unbound */
    (data_obj*)NULL, /* M-b unbound */
    (data_obj*)NULL, /* M-c unbound */
    (data_obj*)NULL, /* M-d unbound */
    (data_obj*)NULL, /* M-e unbound */
    (data_obj*)NULL, /* M-f unbound */
    (data_obj*)NULL, /* M-g unbound */
    (data_obj*)NULL, /* M-h unbound */
    (data_obj*)NULL, /* M-i unbound */
    (data_obj*)NULL, /* M-j unbound */
    (data_obj*)NULL, /* M-k unbound */
    (data_obj*)NULL, /* M-l unbound */
    (data_obj*)NULL, /* M-m unbound */
    (data_obj*)NULL, /* M-n unbound */
    (data_obj*)NULL, /* M-o unbound */
    (data_obj*)NULL, /* M-p unbound */
    (data_obj*)NULL, /* M-q unbound */
    (data_obj*)NULL, /* M-r unbound */
    (data_obj*)NULL, /* M-s unbound */
    (data_obj*)NULL, /* M-t unbound */
    (data_obj*)NULL, /* M-u unbound */
    (data_obj*)NULL, /* M-v unbound */
    (data_obj*)NULL, /* M-w unbound */
    (data_obj*)NULL, /* M-x unbound */
    (data_obj*)NULL, /* M-y unbound */
    (data_obj*)NULL, /* M-z unbound */
    (data_obj*)NULL, /* M-{ unbound */
    (data_obj*)NULL, /* M-| unbound */
    (data_obj*)NULL, /* M-} unbound */
    (data_obj*)NULL, /* M-~ unbound */
    (data_obj*)NULL, /* M-^? unbound */
#endif		     /* NCHARS != 128 */
};

#ifdef PCNONASCII
/* These are codes generated by non-ASCII keys on an IBM-PC keyboard.
 * Codes marked with [E] are only generated by enhanced keyboards.
 * The codes 171 to 183 are synthesized by JOVE when it detects
 * shift + a code in 71 to 83.
 */
data_obj* NonASCIIKeys[NCHARS] = {
    (data_obj*)NULL,	       /* ^@ unbound */
    (data_obj*)NULL,	       /* ^A unbound */
    (data_obj*)NULL,	       /* ^B unbound */
    (data_obj*)NULL,	       /* ^C unbound */
    (data_obj*)NULL,	       /* ^D unbound */
    (data_obj*)NULL,	       /* ^E unbound */
    (data_obj*)NULL,	       /* ^F unbound */
    (data_obj*)NULL,	       /* ^G unbound */
    (data_obj*)NULL,	       /* ^H unbound */
    (data_obj*)NULL,	       /* ^I unbound */
    (data_obj*)NULL,	       /* ^J unbound */
    (data_obj*)NULL,	       /* ^K unbound */
    (data_obj*)NULL,	       /* ^L unbound */
    (data_obj*)NULL,	       /* ^M unbound */
    (data_obj*)NULL,	       /* ^N unbound */
    (data_obj*)NULL,	       /* ^O unbound */
    (data_obj*)&commands[159], /* ^P query-replace-string */
    (data_obj*)&commands[34],  /* ^Q copy-region */
    (data_obj*)&commands[89],  /* ^R forward-sentence */
    (data_obj*)&commands[168], /* ^S replace-string */
    (data_obj*)NULL,	       /* ^T unbound */
    (data_obj*)&commands[238], /* ^U yank-pop */
    (data_obj*)&commands[29],  /* ^V case-word-upper */
    (data_obj*)&commands[124], /* ^W make-macro-interactive */
    (data_obj*)NULL,	       /* ^X unbound */
    (data_obj*)NULL,	       /* ^Y unbound */
    (data_obj*)NULL,	       /* ^Z unbound */
    (data_obj*)NULL,	       /* ESC unbound */
    (data_obj*)NULL,	       /* ^\ unbound */
    (data_obj*)NULL,	       /* ^] unbound */
    (data_obj*)&commands[11],  /* ^^ backward-sentence */
    (data_obj*)NULL,	       /* ^_ unbound */
    (data_obj*)&commands[107], /*   kill-next-word */
    (data_obj*)&commands[90],  /* ! forward-word */
    (data_obj*)&commands[93],  /* " goto-line */
    (data_obj*)NULL,	       /* # unbound */
    (data_obj*)&commands[78],  /* $ fill-paragraph */
    (data_obj*)&commands[115], /* % kill-to-end-of-sentence */
    (data_obj*)&commands[28],  /* & case-word-lower */
    (data_obj*)NULL,	       /* ' unbound */
    (data_obj*)NULL,	       /* ( unbound */
    (data_obj*)NULL,	       /* ) unbound */
    (data_obj*)NULL,	       /* * unbound */
    (data_obj*)NULL,	       /* + unbound */
    (data_obj*)&commands[171], /* , scroll-down */
    (data_obj*)&commands[75],  /* - execute-named-command */
    (data_obj*)&commands[27],  /* . case-word-capitalize */
    (data_obj*)&commands[144], /* / previous-page */
    (data_obj*)&commands[13],  /* 0 backward-word */
    (data_obj*)NULL,	       /* 1 unbound */
    (data_obj*)&commands[84],  /* 2 first-non-blank */
    (data_obj*)NULL,	       /* 3 unbound */
    (data_obj*)NULL,	       /* 4 unbound */
    (data_obj*)NULL,	       /* 5 unbound */
    (data_obj*)NULL,	       /* 6 unbound */
    (data_obj*)NULL,	       /* 7 unbound */
    (data_obj*)NULL,	       /* 8 unbound */
    (data_obj*)NULL,	       /* 9 unbound */
    (data_obj*)NULL,	       /* : unbound */
    (data_obj*)NULL,	       /* ; unbound */
    (data_obj*)NULL,	       /* < unbound */
    (data_obj*)NULL,	       /* = unbound */
    (data_obj*)NULL,	       /* > unbound */
    (data_obj*)NULL,	       /* ? unbound */
    (data_obj*)NULL,	       /* @ unbound */
    (data_obj*)NULL,	       /* A unbound */
    (data_obj*)NULL,	       /* B unbound */
    (data_obj*)NULL,	       /* C unbound */
    (data_obj*)NULL,	       /* D unbound */
    (data_obj*)NULL,	       /* E unbound */
    (data_obj*)NULL,	       /* F unbound */
    (data_obj*)&commands[16],  /* G beginning-of-line */
    (data_obj*)&commands[143], /* H previous-line */
    (data_obj*)&commands[144], /* I previous-page */
    (data_obj*)NULL,	       /* J unbound */
    (data_obj*)&commands[7],   /* K backward-character */
    (data_obj*)NULL,	       /* L unbound */
    (data_obj*)&commands[85],  /* M forward-character */
    (data_obj*)NULL,	       /* N unbound */
    (data_obj*)&commands[69],  /* O end-of-line */
    (data_obj*)&commands[130], /* P next-line */
    (data_obj*)&commands[131], /* Q next-page */
    (data_obj*)&commands[134], /* R over-write-mode */
    (data_obj*)NULL,	       /* S unbound */
    (data_obj*)NULL,	       /* T unbound */
    (data_obj*)NULL,	       /* U unbound */
    (data_obj*)NULL,	       /* V unbound */
    (data_obj*)NULL,	       /* W unbound */
    (data_obj*)NULL,	       /* X unbound */
    (data_obj*)NULL,	       /* Y unbound */
    (data_obj*)NULL,	       /* Z unbound */
    (data_obj*)NULL,	       /* [ unbound */
    (data_obj*)NULL,	       /* \ unbound */
    (data_obj*)NULL,	       /* ] unbound */
    (data_obj*)NULL,	       /* ^ unbound */
    (data_obj*)NULL,	       /* _ unbound */
    (data_obj*)NULL,	       /* ` unbound */
    (data_obj*)NULL,	       /* a unbound */
    (data_obj*)NULL,	       /* b unbound */
    (data_obj*)NULL,	       /* c unbound */
    (data_obj*)NULL,	       /* d unbound */
    (data_obj*)NULL,	       /* e unbound */
    (data_obj*)NULL,	       /* f unbound */
    (data_obj*)NULL,	       /* g unbound */
    (data_obj*)NULL,	       /* h unbound */
    (data_obj*)NULL,	       /* i unbound */
    (data_obj*)NULL,	       /* j unbound */
    (data_obj*)NULL,	       /* k unbound */
    (data_obj*)NULL,	       /* l unbound */
    (data_obj*)NULL,	       /* m unbound */
    (data_obj*)NULL,	       /* n unbound */
    (data_obj*)NULL,	       /* o unbound */
    (data_obj*)NULL,	       /* p unbound */
    (data_obj*)NULL,	       /* q unbound */
    (data_obj*)NULL,	       /* r unbound */
    (data_obj*)&commands[13],  /* s backward-word */
    (data_obj*)&commands[90],  /* t forward-word */
    (data_obj*)&commands[68],  /* u end-of-file */
    (data_obj*)&commands[132], /* v next-window */
    (data_obj*)&commands[15],  /* w beginning-of-file */
    (data_obj*)&commands[180], /* x select-buffer-1 */
    (data_obj*)&commands[182], /* y select-buffer-2 */
    (data_obj*)&commands[183], /* z select-buffer-3 */
    (data_obj*)&commands[184], /* { select-buffer-4 */
    (data_obj*)&commands[185], /* | select-buffer-5 */
    (data_obj*)&commands[186], /* } select-buffer-6 */
    (data_obj*)&commands[187], /* ~ select-buffer-7 */
    (data_obj*)&commands[188], /* ^? select-buffer-8 */
    (data_obj*)&commands[189], /* M-^@ select-buffer-9 */
    (data_obj*)&commands[181], /* M-^A select-buffer-10 */
    (data_obj*)NULL,	       /* M-^B unbound */
    (data_obj*)NULL,	       /* M-^C unbound */
    (data_obj*)&commands[145], /* M-^D previous-window */
    (data_obj*)NULL,	       /* M-^E unbound */
    (data_obj*)NULL,	       /* M-^F unbound */
    (data_obj*)NULL,	       /* M-^G unbound */
    (data_obj*)NULL,	       /* M-^H unbound */
    (data_obj*)NULL,	       /* M-^I unbound */
    (data_obj*)NULL,	       /* M-^J unbound */
    (data_obj*)NULL,	       /* M-^K unbound */
    (data_obj*)NULL,	       /* M-^L unbound */
    (data_obj*)NULL,	       /* M-^M unbound */
    (data_obj*)NULL,	       /* M-^N unbound */
    (data_obj*)NULL,	       /* M-^O unbound */
    (data_obj*)NULL,	       /* M-^P unbound */
    (data_obj*)NULL,	       /* M-^Q unbound */
    (data_obj*)NULL,	       /* M-^R unbound */
    (data_obj*)NULL,	       /* M-^S unbound */
    (data_obj*)NULL,	       /* M-^T unbound */
    (data_obj*)NULL,	       /* M-^U unbound */
    (data_obj*)NULL,	       /* M-^V unbound */
    (data_obj*)NULL,	       /* M-^W unbound */
    (data_obj*)NULL,	       /* M-^X unbound */
    (data_obj*)NULL,	       /* M-^Y unbound */
    (data_obj*)NULL,	       /* M-^Z unbound */
    (data_obj*)NULL,	       /* M-ESC unbound */
    (data_obj*)NULL,	       /* M-^\ unbound */
    (data_obj*)NULL,	       /* M-^] unbound */
    (data_obj*)NULL,	       /* M-^^ unbound */
    (data_obj*)NULL,	       /* M-^_ unbound */
    (data_obj*)NULL,	       /* M-  unbound */
    (data_obj*)NULL,	       /* M-! unbound */
    (data_obj*)NULL,	       /* M-" unbound */
    (data_obj*)NULL,	       /* M-# unbound */
    (data_obj*)NULL,	       /* M-$ unbound */
    (data_obj*)NULL,	       /* M-% unbound */
    (data_obj*)NULL,	       /* M-& unbound */
    (data_obj*)NULL,	       /* M-' unbound */
    (data_obj*)NULL,	       /* M-( unbound */
    (data_obj*)NULL,	       /* M-) unbound */
    (data_obj*)NULL,	       /* M-* unbound */
    (data_obj*)NULL,	       /* M-+ unbound */
    (data_obj*)NULL,	       /* M-, unbound */
    (data_obj*)NULL,	       /* M-- unbound */
    (data_obj*)NULL,	       /* M-. unbound */
    (data_obj*)NULL,	       /* M-/ unbound */
    (data_obj*)NULL,	       /* M-0 unbound */
    (data_obj*)NULL,	       /* M-1 unbound */
    (data_obj*)NULL,	       /* M-2 unbound */
    (data_obj*)NULL,	       /* M-3 unbound */
    (data_obj*)NULL,	       /* M-4 unbound */
    (data_obj*)NULL,	       /* M-5 unbound */
    (data_obj*)NULL,	       /* M-6 unbound */
    (data_obj*)NULL,	       /* M-7 unbound */
    (data_obj*)NULL,	       /* M-8 unbound */
    (data_obj*)NULL,	       /* M-9 unbound */
    (data_obj*)NULL,	       /* M-: unbound */
    (data_obj*)NULL,	       /* M-; unbound */
    (data_obj*)NULL,	       /* M-< unbound */
    (data_obj*)NULL,	       /* M-= unbound */
    (data_obj*)NULL,	       /* M-> unbound */
    (data_obj*)NULL,	       /* M-? unbound */
    (data_obj*)NULL,	       /* M-@ unbound */
    (data_obj*)NULL,	       /* M-A unbound */
    (data_obj*)NULL,	       /* M-B unbound */
    (data_obj*)NULL,	       /* M-C unbound */
    (data_obj*)NULL,	       /* M-D unbound */
    (data_obj*)NULL,	       /* M-E unbound */
    (data_obj*)NULL,	       /* M-F unbound */
    (data_obj*)NULL,	       /* M-G unbound */
    (data_obj*)NULL,	       /* M-H unbound */
    (data_obj*)NULL,	       /* M-I unbound */
    (data_obj*)NULL,	       /* M-J unbound */
    (data_obj*)NULL,	       /* M-K unbound */
    (data_obj*)NULL,	       /* M-L unbound */
    (data_obj*)NULL,	       /* M-M unbound */
    (data_obj*)NULL,	       /* M-N unbound */
    (data_obj*)NULL,	       /* M-O unbound */
    (data_obj*)NULL,	       /* M-P unbound */
    (data_obj*)NULL,	       /* M-Q unbound */
    (data_obj*)NULL,	       /* M-R unbound */
    (data_obj*)NULL,	       /* M-S unbound */
    (data_obj*)NULL,	       /* M-T unbound */
    (data_obj*)NULL,	       /* M-U unbound */
    (data_obj*)NULL,	       /* M-V unbound */
    (data_obj*)NULL,	       /* M-W unbound */
    (data_obj*)NULL,	       /* M-X unbound */
    (data_obj*)NULL,	       /* M-Y unbound */
    (data_obj*)NULL,	       /* M-Z unbound */
    (data_obj*)NULL,	       /* M-[ unbound */
    (data_obj*)NULL,	       /* M-\ unbound */
    (data_obj*)NULL,	       /* M-] unbound */
    (data_obj*)NULL,	       /* M-^ unbound */
    (data_obj*)NULL,	       /* M-_ unbound */
    (data_obj*)NULL,	       /* M-` unbound */
    (data_obj*)NULL,	       /* M-a unbound */
    (data_obj*)NULL,	       /* M-b unbound */
    (data_obj*)NULL,	       /* M-c unbound */
    (data_obj*)NULL,	       /* M-d unbound */
    (data_obj*)NULL,	       /* M-e unbound */
    (data_obj*)NULL,	       /* M-f unbound */
    (data_obj*)NULL,	       /* M-g unbound */
    (data_obj*)NULL,	       /* M-h unbound */
    (data_obj*)NULL,	       /* M-i unbound */
    (data_obj*)NULL,	       /* M-j unbound */
    (data_obj*)NULL,	       /* M-k unbound */
    (data_obj*)NULL,	       /* M-l unbound */
    (data_obj*)NULL,	       /* M-m unbound */
    (data_obj*)NULL,	       /* M-n unbound */
    (data_obj*)NULL,	       /* M-o unbound */
    (data_obj*)NULL,	       /* M-p unbound */
    (data_obj*)NULL,	       /* M-q unbound */
    (data_obj*)NULL,	       /* M-r unbound */
    (data_obj*)NULL,	       /* M-s unbound */
    (data_obj*)NULL,	       /* M-t unbound */
    (data_obj*)NULL,	       /* M-u unbound */
    (data_obj*)NULL,	       /* M-v unbound */
    (data_obj*)NULL,	       /* M-w unbound */
    (data_obj*)NULL,	       /* M-x unbound */
    (data_obj*)NULL,	       /* M-y unbound */
    (data_obj*)NULL,	       /* M-z unbound */
    (data_obj*)NULL,	       /* M-{ unbound */
    (data_obj*)NULL,	       /* M-| unbound */
    (data_obj*)NULL,	       /* M-} unbound */
    (data_obj*)NULL,	       /* M-~ unbound */
    (data_obj*)NULL,	       /* M-^? unbound */
};
#endif /* PCNONASCII */
char JoveCompiled[sizeof(JoveCompiled)] = "(unknown)";
char JoveLinked[sizeof(JoveLinked)]	= "(unknown)";
