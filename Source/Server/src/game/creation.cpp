/*
 * Creating: items and characters from their templates (unique items, the
 * item pool, made-up names), NPCs with their rare weapons and bonus items,
 * and a character's items going again. Static Item, Character and Npc
 * functions, declared in core/entity/item/item.h, character.h and player.h.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/server.h"
#include "core/helper.h"
#include "core/entity.h"
#include "app/game.h"
#include "app/game_log.h"

/* a made-up name of two or three syllables into buf (40 bytes) */
static void make_name(char *buf)
{
    static const char *syl1[] = {"thi",  "ar",  "an",  "un",  "iss", "ish", "urs", "ur",  "ent", "esh", "ash", "jey",
                                 "jay",  "dur", "lon", "lan", "len", "lun", "so",  "lur", "gar", "cry", "au",  "dau",
                                 "dei",  "zir", "zil", "sol", "luc", "ni",  "bus", "mid", "err", "doo", "do",  "al",
                                 "ea",   "jac", "ta",  "bi",  "vae", "rif", "tol", "nim", "ru",  "li",  "fro", "sam",
                                 "beut", "bil", "ga",  "nee", "ara", "rho", "dan", "va",  "lan", "cec", "cic", "cac",
                                 "cuc",  "ix",  "vea", "cya", "hie", "bo",  "ni",  "do",  "sar", "phe", "ho",  "cos",
                                 "sin",  "tan", "mul", "har", "gur", "tar", "a",   "e",   "i",   "o",   "u",   "je",
                                 "ho",   "if",  "jai", "coy", "ya",  "pa",  "pul", "pil", "rez", "rel", "rar", "dom",
                                 "rom",  "tom", "ar",  "ur",  "ir",  "er",  "yr",  "li",  "la",  "lu",  "lo"};
    static const char *syl2[] = {"tar", "tur", "kar", "kur", "kan", "tan", "gar", "gur", "run"};
    static const char *syl3[] = {"a", "e", "i", "o", "u"};

    int n;

    buf[0] = 0;

    n = random() % (sizeof(syl1) / sizeof(char *));
    strcat(buf, syl1[n]);
    buf[0] = toupper(buf[0]);

    n = random() % (sizeof(syl2) / sizeof(char *));
    strcat(buf, syl2[n]);

    if (random() % 2) {
        return;
    }

    n = random() % (sizeof(syl3) / sizeof(char *));
    strcat(buf, syl3[n]);
}

Item Item::create(int temp)
{
    int n, m;
    unsigned long long prof;

    if (!ItemTemplate(temp).sane()) {
        return Item();
    }

    prof = game().profiler.start();

    if (ItemTemplate(temp)->used == USE_EMPTY) {
        xlog("god_create_item(): unused template.");
        game().profiler.stop(23, prof);
        return Item();
    }

    n = game().item_pool.take().nr();
    if (!n) {
        xlog("god_create_item (god.cpp): MAXITEM reached");
        game().profiler.stop(23, prof);
        return Item();
    }

    if (ItemTemplate(temp)->flags & IF_UNIQUE) {
        for (m = 1; m < MAXITEM; m++) {
            if (Item(m)->used != USE_EMPTY && Item(m)->temp == temp) {
                break;
            }
        }

        if (m < MAXITEM) {
            game().profiler.stop(23, prof);
            return Item();
        }
    }

    Item(n).rec() = ItemTemplate(temp).rec();
    Item(n)->temp = temp;

    game().profiler.stop(23, prof);

    return Item(n);
}

Item Item::create_or_log(int temp, const char *where)
{
    Item in = create(temp);
    if (!in) {
        xlog("god_create_item failed in %s", where);
    }
    return in;
}

Character Character::create(int temp, int withitems)
{
    int n, m, tmp, flag = 0;

    for (n = 1; n < MAXCHARS; n++) {
        if (Character(n)->used == USE_EMPTY) {
            break;
        }
    }

    if (n == MAXCHARS) {
        xlog("god_create_char (god.cpp): MAXCHARS reached!");
        return Character();
    }
    Character c(n);

    c.rec() = CharTemplate(temp).rec();
    c->pass1 = RANDOM(0x3fffffff);
    c->pass2 = RANDOM(0x3fffffff);
    c->temp = temp;

    while (1) {
        make_name(c->name);
        for (m = 1; m < MAXCHARS; m++) {
            if (m == n) {
                continue;
            }
            if (!strcmp(c->name, Character(m)->name)) {
                break;
            }
        }
        if (m == MAXCHARS) {
            break;
        }
    }
    copy_text(c->reference, c->name);

    format_text(c->description, "%s is a %s%s%s%s%s. %s%s%s looks somewhat nondescript.", c->name,
                (c->kindred & KIN_TEMPLAR) ? "Templar" : "", (c->kindred & KIN_HARAKIM) ? "Harakim" : "",
                (c->kindred & KIN_MERCENARY) ? "Mercenary" : "", (c->kindred & KIN_SEYAN_DU) ? "Seyan'Du" : "",
                !(c->kindred & (KIN_TEMPLAR | KIN_HARAKIM | KIN_MERCENARY | KIN_SEYAN_DU)) ? "Monster" : "",
                (c->kindred & KIN_MALE) ? "He" : "", (c->kindred & KIN_FEMALE) ? "She" : "",
                (c->kindred & KIN_MONSTER) ? "It" : "");

    for (m = 0; m < MAXCHDATA; m++) {
        c->data[m] = 0;
    }
    c->attack_cn = 0;
    c->skill_nr = 0;
    c->goto_x = 0;
    c->use_nr = 0;
    c->misc_action = 0;
    c->stunned = 0;
    c->retry = 0;
    c->dir = DX_DOWN;

    for (m = 0; m < MAXINV; m++) {
        if ((tmp = c->item[m]) != 0) {
            if (withitems) {
                tmp = Item::create(tmp).nr();
                if (!tmp) {
                    flag = 1;
                }
                Item(tmp)->carried = n;
            } else {
                tmp = 0;
            }
            c->item[m] = tmp;
        }
    }

    for (m = 0; m < MAXWORN; m++) {
        if ((tmp = c->worn[m]) != 0) {
            if (withitems) {
                tmp = Item::create(tmp).nr();
                if (!tmp) {
                    flag = 1;
                }
                Item(tmp)->carried = n;
            } else {
                tmp = 0;
            }
            c->worn[m] = tmp;
        }
    }

    for (m = 0; m < MAXSPELL; m++) {
        if (c->spell[m] != 0) {
            c->spell[m] = 0;
        }
    }

    if ((tmp = c->citem) != 0) {
        if (withitems) {
            tmp = Item::create(tmp).nr();
            if (!tmp) {
                flag = 1;
            }
            Item(tmp)->carried = n;
        } else {
            tmp = 0;
        }
        c->citem = tmp;
    }

    if (flag) {
        c.destroy_items();
        c->used = USE_EMPTY;
        return Character();
    }

    c->a_end = 1000000;
    c->a_hp = 1000000;
    c->a_mana = 1000000;

    c.update();

    return c;
}

void Character::destroy_items() const
{
    Character cn = *this;
    int n, in;

    for (auto [slot, it] : cn.inventory()) {
        cn->item[slot] = 0;
        if (it.nr() > 0 && it.nr() < MAXITEM) {
            it->used = USE_EMPTY;
        }
    }
    for (n = 0; n < MAXWORN; n++) {
        if ((in = cn->worn[n]) != 0) {
            cn->worn[n] = 0;
            if (in > 0 && in < MAXITEM) {
                Item(in)->used = USE_EMPTY;
            }
        }
        if ((in = cn->spell[n]) != 0) {
            cn->spell[n] = 0;
            if (in > 0 && in < MAXITEM) {
                Item(in)->used = USE_EMPTY;
            }
        }
    }
    if (!cn.hand().empty()) {
        in = cn.hand().item().nr();
        cn.hand().clear();
        if (in > 0 && in < MAXITEM) {
            Item(in)->used = USE_EMPTY;
        }
    }
    if (cn.is_player()) {
        for (n = 0; n < MAXDEPOT; n++) {
            if ((in = cn->depot[n]) != 0) {
                cn->depot[n] = 0;
                if (in > 0 && in < MAXITEM) {
                    Item(in)->used = USE_EMPTY;
                }
            }
        }
    }
    cn.update();
}

Item Item::create_for(int temp, Character cn)
{
    int in = 0;

    if (!in && cn->alignment < 0 && !RANDOM(150)) {
        switch (temp) // gorn uniques
        {
        case IT_BRONZE_DAGGER:
            in = Item::create(IT_GORN_BRONZE_DAGGER).nr();
            break; // bronze dagger
        case IT_STEEL_DAGGER:
            in = Item::create(IT_GORN_STEEL_DAGGER).nr();
            break; // steel dagger
        case IT_GOLDEN_DAGGER:
            in = Item::create(IT_GORN_GOLDEN_DAGGER).nr();
            break; // gold dagger
        case IT_CRYSTAL_DAGGER:
            in = Item::create(IT_GORN_CRYSTAL_DAGGER).nr();
            break; // crystal dagger
        case IT_TITANIUM_DAGGER:
            in = Item::create(IT_GORN_TITANIUM_DAGGER).nr();
            break; // titan dagger
        case IT_BRONZE_SWORD:
            in = Item::create(IT_GORN_BRONZE_SWORD).nr();
            break; // bronze sword
        case IT_STEEL_SWORD:
            in = Item::create(IT_GORN_STEEL_SWORD).nr();
            break; // steel sword
        case IT_GOLDEN_SWORD:
            in = Item::create(IT_GORN_GOLDEN_SWORD).nr();
            break; // gold sword
        case IT_CRYSTAL_SWORD:
            in = Item::create(IT_GORN_CRYSTAL_SWORD).nr();
            break; // crystal sword
        case IT_TITANIUM_SWORD:
            in = Item::create(IT_GORN_TITANIUM_SWORD).nr();
            break; // titan sword
        case IT_BRONZE_TWOHANDER:
            in = Item::create(IT_GORN_BRONZE_TWOHANDER).nr();
            break; // bronze two
        case IT_STEEL_TWOHANDER:
            in = Item::create(IT_GORN_STEEL_TWOHANDER).nr();
            break; // steel two
        case IT_GOLDEN_TWOHANDER:
            in = Item::create(IT_GORN_GOLDEN_TWOHANDER).nr();
            break; // gold two
        case IT_CRYSTAL_TWOHANDER:
            in = Item::create(IT_GORN_CRYSTAL_TWOHANDER).nr();
            break; // crystal two
        case IT_TITANIUM_TWOHANDER:
            in = Item::create(IT_GORN_TITANIUM_TWOHANDER).nr();
            break; // titan two
        default:
            break;
        }
    }

    if (!in && cn->alignment < 0 && !RANDOM(150)) {
        switch (temp) // kwai uniques
        {
        case IT_BRONZE_DAGGER:
            in = Item::create(IT_KWAI_BRONZE_DAGGER).nr();
            break; // bronze dagger
        case IT_STEEL_DAGGER:
            in = Item::create(IT_KWAI_STEEL_DAGGER).nr();
            break; // steel dagger
        case IT_GOLDEN_DAGGER:
            in = Item::create(IT_KWAI_GOLDEN_DAGGER).nr();
            break; // gold dagger
        case IT_CRYSTAL_DAGGER:
            in = Item::create(IT_KWAI_CRYSTAL_DAGGER).nr();
            break; // crystal dagger
        case IT_TITANIUM_DAGGER:
            in = Item::create(IT_KWAI_TITANIUM_DAGGER).nr();
            break; // titan dagger
        case IT_BRONZE_SWORD:
            in = Item::create(IT_KWAI_BRONZE_SWORD).nr();
            break; // bronze sword
        case IT_STEEL_SWORD:
            in = Item::create(IT_KWAI_STEEL_SWORD).nr();
            break; // steel sword
        case IT_GOLDEN_SWORD:
            in = Item::create(IT_KWAI_GOLDEN_SWORD).nr();
            break; // gold sword
        case IT_CRYSTAL_SWORD:
            in = Item::create(IT_KWAI_CRYSTAL_SWORD).nr();
            break; // crystal sword
        case IT_TITANIUM_SWORD:
            in = Item::create(IT_KWAI_TITANIUM_SWORD).nr();
            break; // titan sword
        case IT_BRONZE_TWOHANDER:
            in = Item::create(IT_KWAI_BRONZE_TWOHANDER).nr();
            break; // bronze two
        case IT_STEEL_TWOHANDER:
            in = Item::create(IT_KWAI_STEEL_TWOHANDER).nr();
            break; // steel two
        case IT_GOLDEN_TWOHANDER:
            in = Item::create(IT_KWAI_GOLDEN_TWOHANDER).nr();
            break; // gold two
        case IT_CRYSTAL_TWOHANDER:
            in = Item::create(IT_KWAI_CRYSTAL_TWOHANDER).nr();
            break; // crystal two
        case IT_TITANIUM_TWOHANDER:
            in = Item::create(IT_KWAI_TITANIUM_TWOHANDER).nr();
            break; // titan two
        default:
            break;
        }
    }

    if (!in && cn->alignment < 0 && !RANDOM(150)) {
        switch (temp) // purple one uniques
        {
        case IT_BRONZE_DAGGER:
            in = Item::create(IT_PURPLE_BRONZE_DAGGER).nr();
            break; // bronze dagger
        case IT_STEEL_DAGGER:
            in = Item::create(IT_PURPLE_STEEL_DAGGER).nr();
            break; // steel dagger
        case IT_GOLDEN_DAGGER:
            in = Item::create(IT_PURPLE_GOLDEN_DAGGER).nr();
            break; // gold dagger
        case IT_CRYSTAL_DAGGER:
            in = Item::create(IT_PURPLE_CRYSTAL_DAGGER).nr();
            break; // crystal dagger
        case IT_TITANIUM_DAGGER:
            in = Item::create(IT_PURPLE_TITANIUM_DAGGER).nr();
            break; // titan dagger
        case IT_BRONZE_SWORD:
            in = Item::create(IT_PURPLE_BRONZE_SWORD).nr();
            break; // bronze sword
        case IT_STEEL_SWORD:
            in = Item::create(IT_PURPLE_STEEL_SWORD).nr();
            break; // steel sword
        case IT_GOLDEN_SWORD:
            in = Item::create(IT_PURPLE_GOLDEN_SWORD).nr();
            break; // gold sword
        case IT_CRYSTAL_SWORD:
            in = Item::create(IT_PURPLE_CRYSTAL_SWORD).nr();
            break; // crystal sword
        case IT_TITANIUM_SWORD:
            in = Item::create(IT_PURPLE_TITANIUM_SWORD).nr();
            break; // titan sword
        case IT_BRONZE_TWOHANDER:
            in = Item::create(IT_PURPLE_BRONZE_TWOHANDER).nr();
            break; // bronze two
        case IT_STEEL_TWOHANDER:
            in = Item::create(IT_PURPLE_STEEL_TWOHANDER).nr();
            break; // steel two
        case IT_GOLDEN_TWOHANDER:
            in = Item::create(IT_PURPLE_GOLDEN_TWOHANDER).nr();
            break; // gold two
        case IT_CRYSTAL_TWOHANDER:
            in = Item::create(IT_PURPLE_CRYSTAL_TWOHANDER).nr();
            break; // crystal two
        case IT_TITANIUM_TWOHANDER:
            in = Item::create(IT_PURPLE_TITANIUM_TWOHANDER).nr();
            break; // titan two
        default:
            break;
        }
    }

    if (!in && cn->alignment < 0 && !RANDOM(150)) {
        switch (temp) // skua uniques
        {
        case IT_BRONZE_DAGGER:
            in = Item::create(IT_SKUA_BRONZE_DAGGER).nr();
            break; // bronze dagger
        case IT_STEEL_DAGGER:
            in = Item::create(IT_SKUA_STEEL_DAGGER).nr();
            break; // steel dagger
        case IT_GOLDEN_DAGGER:
            in = Item::create(IT_SKUA_GOLDEN_DAGGER).nr();
            break; // gold dagger
        case IT_CRYSTAL_DAGGER:
            in = Item::create(IT_SKUA_CRYSTAL_DAGGER).nr();
            break; // crystal dagger
        case IT_TITANIUM_DAGGER:
            in = Item::create(IT_SKUA_TITANIUM_DAGGER).nr();
            break; // titan dagger
        case IT_BRONZE_SWORD:
            in = Item::create(IT_SKUA_BRONZE_SWORD).nr();
            break; // bronze sword
        case IT_STEEL_SWORD:
            in = Item::create(IT_SKUA_STEEL_SWORD).nr();
            break; // steel sword
        case IT_GOLDEN_SWORD:
            in = Item::create(IT_SKUA_GOLDEN_SWORD).nr();
            break; // gold sword
        case IT_CRYSTAL_SWORD:
            in = Item::create(IT_SKUA_CRYSTAL_SWORD).nr();
            break; // crystal sword
        case IT_TITANIUM_SWORD:
            in = Item::create(IT_SKUA_TITANIUM_SWORD).nr();
            break; // titan sword
        case IT_BRONZE_TWOHANDER:
            in = Item::create(IT_SKUA_BRONZE_TWOHANDER).nr();
            break; // bronze two
        case IT_STEEL_TWOHANDER:
            in = Item::create(IT_SKUA_STEEL_TWOHANDER).nr();
            break; // steel two
        case IT_GOLDEN_TWOHANDER:
            in = Item::create(IT_SKUA_GOLDEN_TWOHANDER).nr();
            break; // gold two
        case IT_CRYSTAL_TWOHANDER:
            in = Item::create(IT_SKUA_CRYSTAL_TWOHANDER).nr();
            break; // crystal two
        case IT_TITANIUM_TWOHANDER:
            in = Item::create(IT_SKUA_TITANIUM_TWOHANDER).nr();
            break; // titan two
        default:
            break;
        }
    }
    if (!in) {
        in = Item::create(temp).nr();
        if (in && Item(in)->max_damage > 0) {
            if (RANDOM(2)) {
                Item(in)->current_damage = Item(in)->max_damage + 1;
                item_age(in);
            }
            Item(in)->current_damage = RANDOM(Item(in)->max_damage);
        }
    } else {
        xlog("%s got unique item %s.", cn->name, Item(in)->name);
    }

    return Item(in);
}

Npc Npc::spawn(int n, int drop)
{
    int cn, tmp, m, flag = 0, hasitems = 0, chance;

    for (cn = 1; cn < MAXCHARS; cn++) {
        if (Character(cn)->used == USE_EMPTY) {
            break;
        }
    }
    if (cn == MAXCHARS) {
        xlog("MAXCHARS reached!\n");
        return Npc();
    }
    Character c(cn);

    c.rec() = CharTemplate(n).rec();
    c->pass1 = RANDOM(0x3fffffff);
    c->pass2 = RANDOM(0x3fffffff);
    c->temp = n;

    for (m = 0; m < MAXINV; m++) {
        if ((tmp = c->item[m]) != 0) {
            tmp = Item::create(tmp).nr();
            if (!tmp) {
                flag = 1;
                c->item[m] = 0;
            } else {
                Item(tmp)->carried = cn;
                c->item[m] = tmp;
                hasitems = 1;
            }
        }
    }

    for (m = 0; m < MAXWORN; m++) {
        if ((tmp = c->worn[m]) != 0) {
            tmp = Item::create_for(tmp, c).nr();
            if (!tmp) {
                flag = 1;
                c->worn[m] = 0;
            } else {
                Item(tmp)->carried = cn;
                c->worn[m] = tmp;
                hasitems = 1;
            }
        }
    }

    for (m = 0; m < MAXSPELL; m++) {
        if (c->spell[m] != 0) {
            c->spell[m] = 0;
        }
    }

    if ((tmp = c->citem) != 0) {
        tmp = Item::create(tmp).nr();
        if (!tmp) {
            flag = 1;
            c.hand().clear();
        } else {
            Item(tmp)->carried = cn;
            c->citem = tmp;
        }
    }

    if (flag) {
        c.destroy_items();
        c->used = USE_EMPTY;
        return Npc();
    }

    c->a_end = 1000000;
    c->a_hp = 1000000;
    if (c->skill[SK_MEDIT][ST_BARE]) {
        c->a_mana = 1000000;
    } else {
        c->a_mana = RANDOM(8) * RANDOM(8) * RANDOM(8) * RANDOM(8) * 100;
    }
    c->dir = DX_DOWN;
    c->data[CHD_AWAKE] = minutes(1);

    chance = 25;
    if (!c->skill[SK_MEDIT][ST_BARE] && c->a_mana > 15 * 100) {
        chance -= 6;
    }
    if (!c->skill[SK_MEDIT][ST_BARE] && c->a_mana > 30 * 100) {
        chance -= 6;
    }
    if (!c->skill[SK_MEDIT][ST_BARE] && c->a_mana > 65 * 100) {
        chance -= 6;
    }

    if (c->alignment < 0) {
        for (m = 0; m < MAXINV; m++) {
            if (c->item[m] == 0 && hasitems) {
                // this check placed here for speed reasons
                // they are the same as in Populator::bonus_belt()
                if (RANDOM(chance) == 0) {
                    tmp = game().populator.bonus_item(c).nr();
                    if (tmp) {
                        Item(tmp)->carried = cn;
                        c->item[m] = tmp;
                    }
                }
                break;
            }
        }

        /*	Added by SoulHunter  04.04.2000	*/
        // creating rainbow belts
        for (m = 0; m < MAXINV; m++) {
            if (c->item[m] == 0 && hasitems) {
                //	item will be created with chance 1 from 10000
                // this check placed here for speed reasons
                if (RANDOM(10000) == 0) {
                    tmp = game().populator.bonus_belt(c).nr();
                    if (tmp) {
                        Item(tmp)->carried = cn;
                        c->item[m] = tmp;
                    }
                }
                break;
            }
        }
        /*	--end	*/
    }

    if (drop) {
        if (!c.place_at(c->x, c->y)) {
            printf("Could not drop char %d\n", n);
            c.destroy_items();
            c->used = USE_EMPTY;
            return Npc();
        }
    }

    c.update();
    globals()->npcs_created++;
    return Npc(c);
}
