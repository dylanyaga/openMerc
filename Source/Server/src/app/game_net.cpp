/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The game's side of the network (game_net.h).
 */
#include "core/server.h"
#include "net/connection.h"
#include "app/game.h"
#include "app/game_net.h"
#include "app/game_log.h"
#include "Common/envelope.h"
#include "Common/wire_sprites.h"

unsigned int GameNetEvents::now(void)
{
    return globals()->ticker;
}

void GameNetEvents::connected(Connection &c)
{
    plog(c.nr(), "New connection");
}

void GameNetEvents::dropping(Connection &c, const char *why)
{
    plog(c.nr(), "%s", why);
    game().login.log_out(Character(c.usnr), c.nr(), 0);
}

void GameNetEvents::queued(unsigned char type, int len)
{
    game().packet_stats.count(type, len);
}

void GameNetEvents::framed(Connection &c, int olen, int ilen)
{
    Character(c.usnr)->comp_volume += olen;
    Character(c.usnr)->raw_volume += ilen;
}

void GameNetEvents::sent(int bytes)
{
    globals()->send += bytes;
}

void GameNetEvents::received(int bytes)
{
    globals()->recv += bytes;
}

unsigned long long GameNetEvents::timer_start(void)
{
    return game().profiler.start();
}

void GameNetEvents::timer_stop(int task, unsigned long long start)
{
    game().profiler.stop(task, start);
}

void xsend(int nr, unsigned char *buf, int len)
{
    if (nr < 1 || nr >= MAXPLAYER || !game().net.connection(nr).connected()) {
        return;
    }
    game().net.connection(nr).queue(buf, len);
}

void xsend_message(int nr, const merc_Envelope &message)
{
    unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];
    size_t n = envelope_encode(message, SV_PROTO, buf, sizeof(buf));

    if (!n) {
        plog(nr, "A message does not fit the frame");
        return;
    }
    if (nr > 0 && nr < MAXPLAYER) {
        tell_sprites(game().net.connection(nr), message);
    }
    xsend(nr, buf, (int)n);
}

namespace {

/* the sprites of a message that a client has not been told of; their names go to it at the end */
class Untold {
  public:
    explicit Untold(Connection &c) : c_(c)
    {}
    ~Untold()
    {
        if (!numbers_.empty()) {
            tell();
        }
    }
    Untold(const Untold &) = delete;
    Untold &operator=(const Untold &) = delete;

    void add(uint32_t number)
    {
        if (!number || number > ITEM_SPRITE_MAX) {
            return;
        }
        if (c_.sprites_told.size() <= number) {
            c_.sprites_told.resize((size_t)number + 1);
        }
        if (!c_.sprites_told[number]) {
            c_.sprites_told[number] = true;
            numbers_.push_back((int)number);
        }
    }

  private:
    Connection &c_;
    std::vector<int> numbers_;

    /* as many names to a message as fit. (Of a number without a name the client says itself that it does not know it.) */
    void tell()
    {
        merc_Envelope e = merc_Envelope_init_zero;
        merc_SpriteNames &names = e.body.sprite_names;
        size_t bytes = 0;

        e.which_body = merc_Envelope_sprite_names_tag;
        for (const int number : numbers_) {
            const std::string &name = game().sprites.name(number);
            const size_t with_it = bytes + name.size() + 8; /* its length, the number, and what they are wrapped in */

            if (name.empty() || name.size() > SPRITE_NAME_MAX) {
                continue;
            }
            if (names.sprite_count == std::size(names.sprite) || with_it > ENVELOPE_BODY_MAX) {
                send(e);
                bytes = 0;
            }
            merc_SpriteName &one = names.sprite[names.sprite_count++];

            one.number = (uint32_t)number;
            one.name[name.copy(one.name, SPRITE_NAME_MAX)] = 0;
            bytes += name.size() + 8;
        }
        send(e);
    }
    void send(merc_Envelope &e)
    {
        unsigned char buf[ENVELOPE_HEADER + ENVELOPE_MAX];

        if (e.body.sprite_names.sprite_count) {
            c_.queue(buf, (int)envelope_encode(e, SV_PROTO, buf, sizeof(buf)));
        }
        e.body.sprite_names.sprite_count = 0;
    }
};

} // namespace

void tell_sprites(Connection &c, const merc_Envelope &message)
{
    if (c.connected()) {
        Untold untold(c);

        each_sprite(message, [&untold](uint32_t number, bool) { untold.add(number); });
    }
}

void tell_sprites(Connection &c, const merc_Tile &tile)
{
    if (c.connected()) {
        Untold untold(c);

        each_sprite_of_tile(tile, [&untold](uint32_t number, bool) { untold.add(number); });
    }
}

void forget_told_sprites(void)
{
    for (int n = 1; n < MAXPLAYER; n++) {
        game().net.connection(n).sprites_told.clear();
    }
}

int csend(int nr, unsigned char *buf, int len)
{
    if (nr < 1 || nr >= MAXPLAYER || !game().net.connection(nr).connected()) {
        return -1;
    }
    return game().net.connection(nr).send_raw(buf, len);
}

Connection *Player::session() const
{
    int nr = rec().connection;
    return nr > 0 && nr < MAXPLAYER ? &game().net.connection(nr) : nullptr;
}
