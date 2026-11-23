/*
 * What using a skill or spell does (skill_driver.cpp): one table entry per
 * skill number (SK_* in data.h) instead of a switch. An entry either has a
 * handler (magic = it fails where magic doesn't work, CF_NOMAGIC) or a
 * note telling the player the skill works by itself. Skills without an
 * entry can't be used ("You cannot use this skill/spell.").
 */
#ifndef OPENMERC_SKILLS_H
#define OPENMERC_SKILLS_H

struct SkillUse {
    void (*use)(int cn);
    bool magic;
    const char *note;
};

/* nullptr: this skill can't be used directly */
const SkillUse *skill_use(int nr);

#endif
