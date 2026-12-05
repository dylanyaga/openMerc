/*
 * The god commands' work (god.cpp); the # commands themselves are
 * game/commands.cpp's table.
 */
#ifndef OPENMERC_GOD_H
#define OPENMERC_GOD_H

class Character;
class Item;

/* #lookdepot, #lookinv, #lookequip: one kind of a character's items, listed to a god */
class GodLook {
  public:
    void show(Character cn, const char *cv) const;

  protected:
    ~GodLook() = default;
    /* the heading's start: "<title> : <name>" */
    virtual const char *title() const = 0;
    /* tells cn a line() per item of co's, returns how many */
    virtual int list(Character cn, Character co) const = 0;
    static void line(Character cn, Item it);
};

class DepotLook final : public GodLook {
    const char *title() const override;
    int list(Character cn, Character co) const override;
};

class InventoryLook final : public GodLook {
    const char *title() const override;
    int list(Character cn, Character co) const override;
};

class EquipmentLook final : public GodLook {
    const char *title() const override;
    int list(Character cn, Character co) const override;
};

/* #raise, #lower: a god gives or takes experience points */
class ExpChange {
  public:
    void apply(Character cn, Character co, int v) const;

  protected:
    ~ExpChange() = default;
    /* the answer to a negative amount */
    virtual const char *negative_text() const = 0;
    /* "Raised": the god's answer and the log line */
    virtual const char *verb() const = 0;
    /* what co is told, before the amount */
    virtual const char *told() const = 0;
    virtual void change(Character co, int v) const = 0;
    virtual void after(Character co) const
    {}
};

class ExpRaise final : public ExpChange {
    const char *negative_text() const override;
    const char *verb() const override;
    const char *told() const override;
    void change(Character co, int v) const override;
    void after(Character co) const override;
};

class ExpLower final : public ExpChange {
    const char *negative_text() const override;
    const char *verb() const override;
    const char *told() const override;
    void change(Character co, int v) const override;
};

void god_steal(Character cn, const char *cv, const char *ci);
void god_goto(Character cn, Character co, const char *cx, const char *cy);
void god_info(Character cn, Character co);
void god_who(Character cn);
void god_create(Character cn, int in);
void god_summon(Character cn, char *spec1, char *spec2, char *spec3);
int god_thrall(Character cn, char *spec1, char *spec2);
void god_mirror(Character cn, char *spec1, char *spec2);
void god_tavern(Character cn);
void god_build(Character cn, int x);
void god_set_flag(Character cn, Character co, unsigned long long flag);
void god_erase(Character cn, Character co, int insist);
void god_donate_item(int in, int place);
void god_gold_char(Character cn, Character co, int v, char *silver);
void god_skill(Character cn, Character co, int n, int val);
int god_save(Character cn, Character co);
void god_luck(Character cn, Character co, int luck);
void user_who(Character cn);
void god_set_purple(Character cn, Character co);
void god_iinfo(Character cn, int in);
void god_tinfo(Character cn, int temp);
void god_slap(Character cn, Character co);
void god_unique(Character cn);
void god_reset_description(Character cn, Character co);
void god_set_name(Character cn, Character co, char *name);
void god_kick(Character cn, Character co);
void god_usurp(Character cn, Character co);
void god_grolm(Character cn);
void god_gargoyle(Character cn);
void god_grolm_info(Character cn);
void god_grolm_start(Character cn);
void god_racechange(Character co, int temp);
void god_minor_racechange(Character cn, int t);
char *int2str(int val);
void god_force(Character cn, char *whom, char *text);
void do_enemy(Character cn, char *npc, char *victim);
void god_exit_usurp(Character cn);
void god_spritechange(Character cn, Character co, int sprite);
void god_add_ban(Character cn, Character co);
void god_del_ban(Character cn, int nr);
void god_list_ban(Character cn);
int god_change_pass(Character cn, Character co, char *pass);
void god_implist(Character cn);
void god_set_gflag(Character cn, int flag);
void god_shutup(Character cn, Character co);

#endif
