/*
 * The client's command line and the server it connects to.
 *
 * The server address is built in (make SERVER=host[:port], see the README;
 * 127.0.0.1:5555 by default) and can be overridden at start:
 *   -h <host>   server name or IPv4 address
 *   -p <port>   server port
 *   -d <dir>    folder with the graphics files (gx00, pnglib)
 *   -t          the old "tricky" display flag
 */
#ifndef OPENMERC_CMDLINE_H
#define OPENMERC_CMDLINE_H

#define CMDLINE_USAGE "Options: -h <server host>  -p <server port>  -d <graphics folder>"

extern char host_addr[84];
extern int host_port;

/* parses the options in s: 1 = fine, -1 = an unknown option or a missing
   value, -2 = text that is not an option */
int parse_cmd(const char *s);

#endif
