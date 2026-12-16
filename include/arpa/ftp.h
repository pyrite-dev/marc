#ifndef __ARPA_FTP_H__
#define __ARPA_FTP_H__

#define TYPE_A 1
#define TYPE_E 2
#define TYPE_I 3
#define TYPE_L 4

#define FORM_N 1
#define FORM_T 2
#define FORM_C 3

#define STRU_F 1
#define STRU_R 2
#define STRU_P 3

#define MODE_S 1
#define MODE_B 2
#define MODE_C 3

#define PRELIM	  1
#define COMPLETE  2
#define CONTINUE  3
#define TRANSIENT 4
#define ERROR	  5

#ifdef FTP_NAMES
static char* typenames[] = {
    "0",
    "ASCII",
    "EBCDIC",
    "Image",
    "Local byte size",
};
static char* formnames[] = {
    "0",
    "Nonprint",
    "Telnet",
    "Carriage Control",
};
static char* strunames[] = {
    "0",
    "File",
    "Record",
    "Page",
};
static char* modenames[] = {
    "0",
    "Stream",
    "Block",
    "Compressed",
};
#endif

#endif
