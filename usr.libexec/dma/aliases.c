#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>

#include "dma.h"

static int
add_alias(char *name, char *dests)
{
	struct alias *al;
	struct stritem *it, **tail;
	char *p, *tok;

	al = calloc(1, sizeof(*al));
	if (al == NULL)
		return (-1);
	al->alias = strdup(name);
	if (al->alias == NULL)
		return (-1);
	tail = &SLIST_FIRST(&al->dests);
	p = dests;
	while (*p != 0) {
		while (*p != 0 && (isspace((unsigned char)*p) || *p == ','))
			p++;
		if (*p == 0)
			break;
		tok = p;
		while (*p != 0 && !isspace((unsigned char)*p) && *p != ',')
			p++;
		if (*p != 0)
			*p++ = 0;
		it = calloc(1, sizeof(*it));
		if (it == NULL)
			return (-1);
		it->str = strdup(tok);
		if (it->str == NULL)
			return (-1);
		*tail = it;
		tail = &SLIST_NEXT(it, next);
	}
	if (SLIST_FIRST(&al->dests) == NULL)
		return (-1);
	LIST_INSERT_HEAD(&aliases, al, next);
	return (0);
}

int
read_aliases(void)
{
	char line[2048], buf[4096];
	FILE *f;
	char *colon, *p;
	int lineno = 0;

	f = fopen(config.aliases, "r");
	if (f == NULL)
		return (0);	/* no aliases file is not fatal */
	buf[0] = 0;
	while (fgets(line, sizeof(line), f) != NULL) {
		lineno++;
		p = strchr(line, '#');
		if (p != NULL)
			*p = 0;
		/* continuation: leading blank joins previous line */
		if ((line[0] == ' ' || line[0] == '\t') && buf[0] != 0) {
			strncat(buf, line, sizeof(buf) - strlen(buf) - 1);
			continue;
		}
		if (buf[0] != 0) {
			colon = strchr(buf, ':');
			if (colon != NULL)
				*colon = 0;
			if (colon == NULL ||
			    add_alias(buf, colon + 1) != 0) {
				syslog(LOG_CRIT, "aliases: bad line near %d",
				    lineno);
				fclose(f);
				return (-1);
			}
		}
		strncpy(buf, line, sizeof(buf) - 1);
		buf[sizeof(buf) - 1] = 0;
		/* strip trailing newline/backslash */
		p = buf + strlen(buf);
		while (p > buf && (p[-1] == '\n' || p[-1] == '\\' ||
		    p[-1] == '\r'))
			*--p = 0;
		/* skip blank/comment-only lines */
		p = buf;
		while (*p != 0 && isspace((unsigned char)*p))
			p++;
		if (*p == 0)
			buf[0] = 0;
		else if (p != buf)
			memmove(buf, p, strlen(p) + 1);
		/* trim spaces around name */
		colon = strchr(buf, ':');
		if (colon != NULL) {
			p = colon;
			while (p > buf && isspace((unsigned char)p[-1]))
				p--;
			if (p != colon)
				memmove(p, colon, strlen(colon) + 1);
		}
	}
	if (buf[0] != 0) {
		colon = strchr(buf, ':');
		if (colon == NULL)
			goto bad;
		*colon = 0;
		if (add_alias(buf, colon + 1) != 0)
			goto bad;
	}
	fclose(f);
	return (0);
bad:
	syslog(LOG_CRIT, "aliases: bad line at end of file");
	fclose(f);
	return (-1);
}
