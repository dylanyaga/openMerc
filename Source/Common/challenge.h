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
 * The login's challenge: the server sends a random number, the client answers
 * with xcrypt() of it. Shared by the server and the client.
 */
#ifndef OPENMERC_COMMON_CHALLENGE_H
#define OPENMERC_COMMON_CHALLENGE_H

inline constexpr char CHALLENGE_KEY[257] = {"\
Ifhjf64hH8sa,-#39ddj843tvxcv0434dvsdc40G#34Trefc349534Y5#34trecerr943\
5#erZt#eA534#5erFtw#Trwec,9345mwrxm gerte-534lMIZDN(/dn8sfn8&DBDB/D&s\
8efnsd897)DDzD'D'D''Dofs,t0943-rg-gdfg-gdf.t,e95.34u.5retfrh.wretv.56\
9v4#asf.59m(D)/ND/DDLD;gd+dsa,fw9r,x  OD(98snfsfa"};

constexpr unsigned int xcrypt(unsigned int val)
{
    unsigned int res = 0;

    res += (unsigned int)(CHALLENGE_KEY[val & 255]);
    res += (unsigned int)(CHALLENGE_KEY[(val >> 8) & 255]) << 8;
    res += (unsigned int)(CHALLENGE_KEY[(val >> 16) & 255]) << 16;
    res += (unsigned int)(CHALLENGE_KEY[(val >> 24) & 255]) << 24;

    return res ^ 0x5a7ce52e;
}

#endif
