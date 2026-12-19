#include <errno.h>

int errno;

const char* sys_errlist[] = {
    "Error 0",

    "Operation not permitted",
    "No such file or directory",
    "No such process",
    "Interrupted system call",
    "Input/output error",
    "Device not configured",
    "Argument list too long",
    "Exec format error",
    "Bad file descriptor",
    "No child processes",
    "Resource deadlock avoided",
    "Cannot allocate memory",
    "Permission denied",
    "Bad address",
    "Block device required",
    "Device busy",
    "File exists",
    "Cross-device link",
    "Operation not supported by device",
    "Not a directory",
    "Is a directory",
    "Invalid argument",
    "Too many open files in system",
    "Too many open files",
    "Inappropriate ioctl for device",
    "Text file busy",
    "File too large",
    "No space left on device",
    "Illegal seek",
    "Read-only file system",
    "Too many links",
    "Broken pipe",

    /* Math software */
    "Numerical argument out of domain",
    "Result too large or too small",

    /* Non-blocking I/O */
    "Resource temporarily unavailable",
    "Operation would block",
    "Operation now in progress",
    "Operation already in progress",

    /* IPC/Network: Argument errors */
    "Socket operation on non-socket",
    "Destination address required",
    "Message too long",
    "Protocol wrong type for socket",
    "Protocol option not available",
    "Protocol not supported",
    "Socket type not supported",
    "Operation not supported",
    "Protocol family not supported",
    "Address family not supported by protocol family",
    "Address already in use",
    "Can't assign requested address",

    /* IPC/Network: Operational errors */
    "Network is down",
    "Network is unreachable",
    "Network dropped connection on reset",
    "Software caused connection abort",
    "Connection reset by peer",
    "No buffer space available",
    "Socket is already connected",
    "Socket is not connected",
    "Can't send after socket shutdown",
    "Too many references: can't splice",
    "Operation timed out",
    "Connection refused",

    "Too many levels of symbolic links",
    "File name too long",

    "No locks available",
    "Function not implemented",
    "Directory not empty",
    "Inappropriate file type or format",

    /* SysV IPC */
    "Identifier removed",
    "No message of desired type",
    "Value too large to be stored in data type",
    "Host is unreachable",
    "Illegal byte sequence",
    "Operation canceled",
    "Owner died",
    "State not recoverable",

    "Host is down"};
int sys_nerr = sizeof(sys_errlist) / sizeof(sys_errlist[0]);
