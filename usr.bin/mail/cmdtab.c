/*
 * Copyright (c) 1980, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. Neither the name of the University nor the names of its contributors
 *    may be used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include "def.h"
#include "extern.h"

/*
 * Mail -- a mail program
 *
 * Define all of the command names and bindings.
 */

struct cmd cmdtab[] = {
    "next", (int (*)(void*))next, NDMLIST, 0, MMNDEL,
    "alias", (int (*)(void*))group, M | RAWLIST, 0, 1000,
    "print", (int (*)(void*))type, MSGLIST, 0, MMNDEL,
    "type", (int (*)(void*))type, MSGLIST, 0, MMNDEL,
    "Type", (int (*)(void*))Type, MSGLIST, 0, MMNDEL,
    "Print", (int (*)(void*))Type, MSGLIST, 0, MMNDEL,
    "visual", (int (*)(void*))visual, I | MSGLIST, 0, MMNORM,
    "top", (int (*)(void*))top, MSGLIST, 0, MMNDEL,
    "touch", (int (*)(void*))stouch, W | MSGLIST, 0, MMNDEL,
    "preserve", (int (*)(void*))preserve, W | MSGLIST, 0, MMNDEL,
    "delete", (int (*)(void*)) delete, W | P | MSGLIST, 0, MMNDEL,
    "dp", (int (*)(void*))deltype, W | MSGLIST, 0, MMNDEL,
    "dt", (int (*)(void*))deltype, W | MSGLIST, 0, MMNDEL,
    "undelete_", (int (*)(void*))undelete_, P | MSGLIST, MDELETED, MMNDEL,
    "unset", (int (*)(void*))unset, M | RAWLIST, 1, 1000,
    "mail", (int (*)(void*))sendmail, R | M | I | STRLIST, 0, 0,
    "mbox", (int (*)(void*))mboxit, W | MSGLIST, 0, 0,
    "more", (int (*)(void*))more, MSGLIST, 0, MMNDEL,
    "page", (int (*)(void*))more, MSGLIST, 0, MMNDEL,
    "More", (int (*)(void*))More, MSGLIST, 0, MMNDEL,
    "Page", (int (*)(void*))More, MSGLIST, 0, MMNDEL,
    "unread", (int (*)(void*))unread, MSGLIST, 0, MMNDEL,
    "!", (int (*)(void*))shell, I | STRLIST, 0, 0,
    "copy", (int (*)(void*))copycmd, M | STRLIST, 0, 0,
    "chdir", (int (*)(void*))schdir, M | RAWLIST, 0, 1,
    "cd", (int (*)(void*))schdir, M | RAWLIST, 0, 1,
    "save", (int (*)(void*))save, STRLIST, 0, 0,
    "source", (int (*)(void*))source, M | RAWLIST, 1, 1,
    "set", (int (*)(void*))set, M | RAWLIST, 0, 1000,
    "shell", (int (*)(void*))dosh, I | NOLIST, 0, 0,
    "version", (int (*)(void*))pversion, M | NOLIST, 0, 0,
    "group", (int (*)(void*))group, M | RAWLIST, 0, 1000,
    "write", (int (*)(void*))swrite, STRLIST, 0, 0,
    "from", (int (*)(void*))from, MSGLIST, 0, MMNORM,
    "file", (int (*)(void*))file, T | M | RAWLIST, 0, 1,
    "folder", (int (*)(void*))file, T | M | RAWLIST, 0, 1,
    "folders", (int (*)(void*))folders, T | M | NOLIST, 0, 0,
    "?", (int (*)(void*))help, M | NOLIST, 0, 0,
    "z", (int (*)(void*))scroll, M | STRLIST, 0, 0,
    "headers", (int (*)(void*))headers, MSGLIST, 0, MMNDEL,
    "help", (int (*)(void*))help, M | NOLIST, 0, 0,
    "=", (int (*)(void*))pdot, NOLIST, 0, 0,
    "Reply", (int (*)(void*))Respond, R | I | MSGLIST, 0, MMNDEL,
    "Respond", (int (*)(void*))Respond, R | I | MSGLIST, 0, MMNDEL,
    "reply", (int (*)(void*))respond, R | I | MSGLIST, 0, MMNDEL,
    "respond", (int (*)(void*))respond, R | I | MSGLIST, 0, MMNDEL,
    "edit", (int (*)(void*))editor, I | MSGLIST, 0, MMNORM,
    "echo", (int (*)(void*))echo, M | RAWLIST, 0, 1000,
    "quit", (int (*)(void*))quitcmd, NOLIST, 0, 0,
    "list", (int (*)(void*))pcmdlist, M | NOLIST, 0, 0,
    "xit", (int (*)(void*))rexit, M | NOLIST, 0, 0,
    "exit", (int (*)(void*))rexit, M | NOLIST, 0, 0,
    "size", (int (*)(void*))messize, MSGLIST, 0, MMNDEL,
    "hold", (int (*)(void*))preserve, W | MSGLIST, 0, MMNDEL,
    "if", (int (*)(void*))ifcmd, F | M | RAWLIST, 1, 1,
    "else", (int (*)(void*))elsecmd, F | M | RAWLIST, 0, 0,
    "endif", (int (*)(void*))endifcmd, F | M | RAWLIST, 0, 0,
    "alternates", (int (*)(void*))alternates, M | RAWLIST, 0, 1000,
    "ignore", (int (*)(void*))igfield, M | RAWLIST, 0, 1000,
    "discard", (int (*)(void*))igfield, M | RAWLIST, 0, 1000,
    "retain", (int (*)(void*))retfield, M | RAWLIST, 0, 1000,
    "saveignore", (int (*)(void*))saveigfield, M | RAWLIST, 0, 1000,
    "savediscard", (int (*)(void*))saveigfield, M | RAWLIST, 0, 1000,
    "saveretain", (int (*)(void*))saveretfield, M | RAWLIST, 0, 1000,
    /*	"Header",	Header,		STRLIST,	0,	1000,	*/
    "core", (int (*)(void*))core, M | NOLIST, 0, 0,
    "#", (int (*)(void*))null, M | NOLIST, 0, 0,
    "clobber", (int (*)(void*))clobber, M | RAWLIST, 0, 1,
    "inc", (int (*)(void*))inc, T | NOLIST, 0, 0,
    0, 0, 0, 0, 0};
