/*
 * CandleKind (game/items/kinds/item_kind.h).
 */
#ifndef OPENMERC_ITEMS_KINDS_USER_CANDLE_CANDLE_KIND_H
#define OPENMERC_ITEMS_KINDS_USER_CANDLE_CANDLE_KIND_H

#include "game/items/kinds/user/user_kind.h"

/* candles: using one lights it; the template does the rest (its light and
   lit sprite for its duration, then the ticker puts it out) (item_use.cpp) */
class CandleKind final : public UserKind {
  public:
    int use_by(Character c, Item it) const override;
};

#endif
