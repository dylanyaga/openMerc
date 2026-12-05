/*
 * A character's values that experience raises (stat.cpp): hitpoints,
 * endurance, mana, an attribute, a skill. Stat::raise() and lower() go the
 * same way for all; each value's class says where it is kept and what
 * raising it costs. Used by Character::raise_*() / lower_*() (stats.cpp)
 * and the pool scrolls (item_magic.cpp).
 */
#ifndef OPENMERC_STAT_H
#define OPENMERC_STAT_H

class Character;

class Stat {
  public:
    /* +1, paid from c's unspent points; false: at 0, at its maximum or
       too dear */
    bool raise(Character c) const;
    /* -1 (not below 10), its cost taken from c's experience total */
    bool lower(Character c) const;

    /* the bare value, its maximum and difficulty, and setting the bare value */
    virtual int bare(Character c) const = 0;
    virtual int maximum(Character c) const = 0;
    virtual int difficulty(Character c) const = 0;
    virtual void set_bare(Character c, int v) const = 0;
    /* what raising it from v costs (RaiseCost) */
    virtual int cost(int v, int difficulty) const = 0;

  protected:
    ~Stat() = default;
};

class HpStat final : public Stat {
  public:
    int bare(Character c) const override;
    int maximum(Character c) const override;
    int difficulty(Character c) const override;
    void set_bare(Character c, int v) const override;
    int cost(int v, int difficulty) const override;
};

class EndStat final : public Stat {
  public:
    int bare(Character c) const override;
    int maximum(Character c) const override;
    int difficulty(Character c) const override;
    void set_bare(Character c, int v) const override;
    int cost(int v, int difficulty) const override;
};

class ManaStat final : public Stat {
  public:
    int bare(Character c) const override;
    int maximum(Character c) const override;
    int difficulty(Character c) const override;
    void set_bare(Character c, int v) const override;
    int cost(int v, int difficulty) const override;
};

/* attribute a (AT_*) */
class AttribStat final : public Stat {
  public:
    constexpr explicit AttribStat(int a) : a_(a)
    {}
    int bare(Character c) const override;
    int maximum(Character c) const override;
    int difficulty(Character c) const override;
    void set_bare(Character c, int v) const override;
    int cost(int v, int difficulty) const override;

  private:
    int a_;
};

/* skill sk (SK_*) */
class SkillStat final : public Stat {
  public:
    constexpr explicit SkillStat(int sk) : sk_(sk)
    {}
    int bare(Character c) const override;
    int maximum(Character c) const override;
    int difficulty(Character c) const override;
    void set_bare(Character c, int v) const override;
    int cost(int v, int difficulty) const override;

  private:
    int sk_;
};

#endif
