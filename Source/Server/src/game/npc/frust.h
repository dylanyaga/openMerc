/*
 * Where an NPC that can't reach its goal tries next (driver.cpp): a spot
 * offset from the goal by -2..2 on each axis, taken from a counter's
 * base-5 digits (x the last digit, y the next).
 */
#ifndef OPENMERC_FRUST_H
#define OPENMERC_FRUST_H

class FrustAxis {
  public:
    /* the offset for counter f: 0, 1, -1, 2, -2 by the axis' digit */
    int off(int f) const
    {
        switch (digit(f) % 5) {
        case 0:
            return 0;
        case 1:
            return 1;
        case 2:
            return -1;
        case 3:
            return 2;
        case 4:
            return -2;
        default:
            return 0;
        }
    }

  protected:
    ~FrustAxis() = default;
    /* the part of f whose last base-5 digit this axis reads */
    virtual int digit(int f) const = 0;
};

class FrustX final : public FrustAxis {
  protected:
    int digit(int f) const override
    {
        return f;
    }
};

class FrustY final : public FrustAxis {
  protected:
    int digit(int f) const override
    {
        return f / 5;
    }
};

#endif
