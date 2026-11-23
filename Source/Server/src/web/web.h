/*
 * merc-server's web port (Phase 5): HTTP on its own thread (cpp-httplib,
 * vendored in ../third_party/httplib), meant to sit behind a reverse proxy
 * (Caddy) that does HTTPS.
 *
 *   /api/...   the JSON API (web_api.h). The HTTP thread never touches the
 *              game: it queues the request and waits; the game loop answers
 *              it between ticks (web_poll), as the console's commands are.
 *              No answer within web_timeout_ms -> 503.
 *   /...       static files from web_root (the public site).
 *
 * server.conf: web_port (8080; 0 = off), web_bind (127.0.0.1: only the
 * proxy on this machine), web_root (web, in the data directory),
 * web_timeout_ms (3000). Kept free of std headers (included after server.h).
 */
#ifndef OPENMERC_WEB_H
#define OPENMERC_WEB_H

/* starts listening as server.conf says; false (logged) if the port can't
   be used (the game runs on without it) */
bool web_start(void);
int web_port(void);             /* the port listened on; 0 = off */
void web_poll(void);            /* game loop, between ticks: answer the queued API requests */
void web_stop(void);            /* stop listening, answer what is still queued with 503 */

#endif
