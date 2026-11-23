/*
 * The public JSON API (Phase 5 web side): what info.cgi showed, as data.
 * Each function reads the world and returns a JSON document; they run on
 * the game loop's thread, between ticks (web.h queues the requests).
 *
 *   status            server statistics, the Astonian date, the moon
 *   who               active players (at most 50; not invisible / no-list / no-who)
 *   gods, staff       (at most 50 each)
 *   top               the 25 with the most experience (no gods, no no-list)
 *   xtop [rank]       the 25 with the most experience per online minute
 *   dtop [rank]       the 25 with the fewest deaths + saves
 *   char <cn>         one player's page (404 for anything that isn't a player)
 *   hog               the 25 characters with the highest data[98] ("CPU usage")
 *   effects           every active effect
 *
 * Same selection, order and numbers as info.cgi (tests/web/api_parity.py
 * compares them on one world).
 */
#ifndef OPENMERC_WEB_API_H
#define OPENMERC_WEB_API_H

#include <map>
#include <string>

struct ApiReply {
    int status = 200;
    std::string json;
};

/* <what> is the path after /api/ ("who", "char/12", ...) */
ApiReply web_api(const std::string &what, const std::map<std::string, std::string> &params);

#endif
