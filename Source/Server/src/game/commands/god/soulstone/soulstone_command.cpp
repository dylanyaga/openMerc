/*
 * SoulstoneCommand (game/commands/god/soulstone/soulstone_command.h).
 */
#include "core/server.h"
#include "game/commands/god/soulstone/soulstone_command.h"
#include "game/items/item_data.h"
#include "core/helper.h"

namespace {

void do_make_soulstone(Character cn, int cexp)
{
    int in, rank;

    in = Item::create(IT_SOULSTONE).nr();
    if (in) {
        rank = Ranks::rank_of(cexp);

        format_text(Item(in)->name, "Soulstone");
        format_text(Item(in)->reference, "soulstone");
        format_text(Item(in)->description, "Level %d soulstone, holding %d exp.", rank, cexp);

        SoulstoneData(Item(in)).set_rank(rank);
        SoulstoneData(Item(in)).set_exp(cexp);
        Item(in)->temp = 0;
        Item(in)->driver = IDR_SOULSTONE;

        cn.take(Item(in));
    }
}

} // namespace

void SoulstoneCommand::run(Character c, CommandArgs &a) const
{
    int cn = c.nr();
    auto &arg = a.arg;
    do_make_soulstone(Character(cn), atoi(arg[1]));
}

const char *SoulstoneCommand::args() const
{
    return "<exp>";
}

const char *SoulstoneCommand::summary() const
{
    return "make a soulstone";
}

const char *SoulstoneCommand::detail() const
{
    return "Puts a soulstone holding that much experience in your backpack.";
}
