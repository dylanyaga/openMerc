/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

 **************************************************************************/

#define ARRAYSIZE(a) (sizeof(a)/sizeof(a[0]))

// Sanity checks on map locations x and y
#define SANEX(x)     ((x) >= 0 && (x) < MAPX)
#define SANEY(y)     ((y) >= 0 && (y) < MAPY)
#define SANEXY(x, y) (SANEX(x) && SANEY(y))

// Convert (x,y) coordinates to absolute position
#define XY2M(x, y) ((x) + (y) * MAPX)




/*
 * The IS_* checks below are the entity handles' methods (entity.h); new
 * code should use Character / Item directly. Each argument is evaluated
 * once.
 */
#include "core/entity.h"

/* *** ITEMS *** */
// Use flag check on a STRUCTURE ELEMENT (works for characters too)
#define IS_USED(x) ((x).used != USE_EMPTY)

#define IS_SANEITEM(in)     (ItemId((int)(in)).sane())
#define IS_USEDITEM(in)     (Item((int)(in)).used())
#define IS_SANEUSEDITEM(in) (Item((int)(in)).sane_used())

/* *** TEMPLATES *** */
// Sanity checks on item templates
#define IS_SANEITEMPLATE(tn) ((tn) > 0 && (tn) < MAXTITEM)
#define IS_SANECTEMPLATE(tn) ((tn) > 0 && (tn) < MAXTCHARS)

/* *** CHARACTERS *** */
#define CHPOSM(cn)          (Character((int)(cn)).pos())

#define IS_SANECHAR(cn)     (CharId((int)(cn)).sane())
#define IS_LIVINGCHAR(cn)   (Character((int)(cn)).living())
#define IS_ACTIVECHAR(cn)   (Character((int)(cn)).active())
#define IS_USEDCHAR(cn)     (Character((int)(cn)).used())
#define IS_SANEUSEDCHAR(cn) (Character((int)(cn)).sane_used())

#define IS_PLAYER(cn)          (Character((int)(cn)).is_player())
#define IS_STAFF(cn)           (Character((int)(cn)).is_staff())
#define IS_GOD(cn)             (Character((int)(cn)).is_god())
#define IS_USURP(cn)           (Character((int)(cn)).is_usurp())
#define IS_IMP(cn)             (Character((int)(cn)).is_imp())
#define IS_QM(cn)              (Character((int)(cn)).is_qm())
#define IS_IGNORING_SPELLS(cn) (Character((int)(cn)).is_ignoring_spells())
#define IS_CCP(cn)             (Character((int)(cn)).is_ccp())
#define IS_BUILDING(cn)        (Character((int)(cn)).is_building())
#define IS_COMPANION(cn)       (Character((int)(cn)).is_companion())
#define IS_INVISIBLE(cn)       (Character((int)(cn)).is_invisible())
#define IS_PURPLE(cn)          (Character((int)(cn)).is_purple())
#define IS_FEMALE(cn)          (Character((int)(cn)).is_female())
#define HE_SHE(cn)             (Character((int)(cn)).he_she())
#define HE_SHE_CAPITAL(cn)     (Character((int)(cn)).he_she_capital())
#define HIS_HER(cn)            (Character((int)(cn)).his_her())
#define HIM_HER(cn)            (Character((int)(cn)).him_her())

// with sanity check
#define IS_SANEPLAYER(cn) (Character((int)(cn)).sane() && Character((int)(cn)).is_player())
#define IS_SANESTAFF(cn)  (Character((int)(cn)).sane() && Character((int)(cn)).is_staff())
#define IS_SANEGOD(cn)    (Character((int)(cn)).sane() && Character((int)(cn)).is_god())
#define IS_SANEUSURP(cn)  (Character((int)(cn)).sane() && Character((int)(cn)).is_usurp())
// IS_SANENPC is derived. No IS_NPC because of... logic.
#define IS_SANENPC(cn)    (Character((int)(cn)).sane() && !Character((int)(cn)).is_player())
#define IS_SANECCP(cn)    (Character((int)(cn)).sane() && Character((int)(cn)).is_ccp())

/* *** SKILLS *** */

// Sanity check on skill number
#define SANESKILL(s) ((s)>=0 && (s)<MAXSKILL)
