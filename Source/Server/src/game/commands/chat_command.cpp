/*
 * The # commands in the order Character::command() tries them
 * (game/commands/chat_command.h): the first whose name the typed word
 * abbreviates and whose rank fits wins, so this order decides what an
 * abbreviation means.
 */
#include "core/server.h"
#include "game/commands/chat_command.h"
#include "game/commands/stop/stop_command.h"
#include "game/commands/player/afk/afk_command.h"
#include "game/commands/player/allow/allow_command.h"
#include "game/commands/staff/announce/announce_command.h"
#include "game/commands/imp/addban/addban_command.h"
#include "game/commands/player/bow/bow_command.h"
#include "game/commands/player/balance/balance_command.h"
#include "game/commands/god/black/black_command.h"
#include "game/commands/creator/build/build_command.h"
#include "game/commands/god/cap/cap_command.h"
#include "game/commands/staff/caution/caution_command.h"
#include "game/commands/imp/ccp/ccp_command.h"
#include "game/commands/god_debug/closenemey/closenemey_command.h"
#include "game/commands/god/create/create_command.h"
#include "game/commands/greater_god/creator_flag/creator_flag_command.h"
#include "game/commands/player/deposit/deposit_command.h"
#include "game/commands/player/depot/depot_command.h"
#include "game/commands/imp/delban/delban_command.h"
#include "game/commands/god_debug/diffi/diffi_command.h"
#include "game/commands/god_debug/effect/effect_command.h"
#include "game/commands/player/emote/emote_command.h"
#include "game/commands/imp/enemy/enemy_command.h"
#include "game/commands/imp/enter/enter_command.h"
#include "game/commands/imp/exit/exit_command.h"
#include "game/commands/god/erase/erase_command.h"
#include "game/commands/player/fightback/fightback_command.h"
#include "game/commands/player/follow/follow_command.h"
#include "game/commands/imp/force/force_command.h"
#include "game/commands/player/gtell/gtell_command.h"
#include "game/commands/player/gold/gold_command.h"
#include "game/commands/god/golden/golden_command.h"
#include "game/commands/player/group/group_command.h"
#include "game/commands/imp/gargoyle/gargoyle_command.h"
#include "game/commands/god/ggold/ggold_command.h"
#include "game/commands/imp/give/give_command.h"
#include "game/commands/imp/goto/goto_command.h"
#include "game/commands/god/god_flag/god_flag_command.h"
#include "game/commands/greater_god/greatergod_flag/greatergod_flag_command.h"
#include "game/commands/greater_god/greaterinv/greaterinv_command.h"
#include "game/commands/imp/grolm/grolm_command.h"
#include "game/commands/imp/grolminfo/grolminfo_command.h"
#include "game/commands/god/grolmstart/grolmstart_command.h"
#include "game/commands/player/help/help_command.h"
#include "game/commands/player/ignore/ignore_command.h"
#include "game/commands/player/iignore/iignore_command.h"
#include "game/commands/god/iinfo/iinfo_command.h"
#include "game/commands/imp/imp_immortal/imp_immortal_command.h"
#include "game/commands/god/god_immortal/god_immortal_command.h"
#include "game/commands/god/imp_flag/imp_flag_command.h"
#include "game/commands/staff/info/info_command.h"
#include "game/commands/god_debug/init/init_command.h"
#include "game/commands/imp/infrared/infrared_command.h"
#include "game/commands/imp/invisible/invisible_command.h"
#include "game/commands/imp/ipshow/ipshow_command.h"
#include "game/commands/imp/itell/itell_command.h"
#include "game/commands/imp/kick/kick_command.h"
#include "game/commands/player/lag/lag_command.h"
#include "game/commands/imp/leave/leave_command.h"
#include "game/commands/creator/light/light_command.h"
#include "game/commands/staff/look/look_command.h"
#include "game/commands/greater_god/lookdepot/lookdepot_command.h"
#include "game/commands/greater_god/lookinv/lookinv_command.h"
#include "game/commands/greater_god/lookequip/lookequip_command.h"
#include "game/commands/god/looting/looting_command.h"
#include "game/commands/god/lower/lower_command.h"
#include "game/commands/imp/luck/luck_command.h"
#include "game/commands/imp/listban/listban_command.h"
#include "game/commands/imp/listimps/listimps_command.h"
#include "game/commands/imp/listgolden/listgolden_command.h"
#include "game/commands/imp/listblack/listblack_command.h"
#include "game/commands/god/mayhem/mayhem_command.h"
#include "game/commands/imp/mark/mark_command.h"
#include "game/commands/player/me/me_command.h"
#include "game/commands/imp/mirror/mirror_command.h"
#include "game/commands/player/noshout/noshout_command.h"
#include "game/commands/imp/nostaff/nostaff_command.h"
#include "game/commands/player/notell/notell_command.h"
#include "game/commands/imp/name/name_command.h"
#include "game/commands/imp/nodesc/nodesc_command.h"
#include "game/commands/imp/nolist/nolist_command.h"
#include "game/commands/imp/noluck/noluck_command.h"
#include "game/commands/imp/nowho/nowho_command.h"
#include "game/commands/imp/npclist/npclist_command.h"
#include "game/commands/god/god_password/god_password_command.h"
#include "game/commands/player/player_password/player_password_command.h"
#include "game/commands/poh_leader/poh/poh_command.h"
#include "game/commands/poh_leader/pol/pol_command.h"
#include "game/commands/god_debug/prof/prof_command.h"
#include "game/commands/god/god_purple/god_purple_command.h"
#include "game/commands/player/player_purple/player_purple_command.h"
#include "game/commands/god/perase/perase_command.h"
#include "game/commands/god_debug/pktcnt/pktcnt_command.h"
#include "game/commands/god_debug/pktcl/pktcl_command.h"
#include "game/commands/imp/raise/raise_command.h"
#include "game/commands/imp/recall/recall_command.h"
#include "game/commands/imp/respawn/respawn_command.h"
#include "game/commands/player/shout/shout_command.h"
#include "game/commands/god/safe/safe_command.h"
#include "game/commands/god/save/save_command.h"
#include "game/commands/player/seen/seen_command.h"
#include "game/commands/god/send/send_command.h"
#include "game/commands/staff/shutup/shutup_command.h"
#include "game/commands/god/skill/skill_command.h"
#include "game/commands/player/skua/skua_command.h"
#include "game/commands/imp/slap/slap_command.h"
#include "game/commands/player/sort/sort_command.h"
#include "game/commands/god/soulstone/soulstone_command.h"
#include "game/commands/god_debug/speedy/speedy_command.h"
#include "game/commands/player/spellignore/spellignore_command.h"
#include "game/commands/imp/sprite/sprite_command.h"
#include "game/commands/staff/stell/stell_command.h"
#include "game/commands/god_debug/stat/stat_command.h"
#include "game/commands/god/staff_flag/staff_flag_command.h"
#include "game/commands/greater_god/steal/steal_command.h"
#include "game/commands/god/summon/summon_command.h"
#include "game/commands/player/tell/tell_command.h"
#include "game/commands/god/tavern/tavern_command.h"
#include "game/commands/imp/temple/temple_command.h"
#include "game/commands/imp/thrall/thrall_command.h"
#include "game/commands/player/time/time_command.h"
#include "game/commands/god/tinfo/tinfo_command.h"
#include "game/commands/god/unique/unique_command.h"
#include "game/commands/imp/usurp/usurp_command.h"
#include "game/commands/staff/staff_who/staff_who_command.h"
#include "game/commands/player/player_who/player_who_command.h"
#include "game/commands/player/wave/wave_command.h"
#include "game/commands/player/withdraw/withdraw_command.h"
#include "game/commands/imp/write/write_command.h"

namespace {

const AfkCommand afk_command;
const AllowCommand allow_command;
const AnnounceCommand announce_command;
const AddbanCommand addban_command;
const BowCommand bow_command;
const BalanceCommand balance_command;
const BlackCommand black_command;
const BuildCommand build_command;
const CapCommand cap_command;
const CautionCommand caution_command;
const CcpCommand ccp_command;
const ClosenemeyCommand closenemey_command;
const CreateCommand create_command;
const CreatorFlagCommand creator_flag_command;
const DepositCommand deposit_command;
const DepotCommand depot_command;
const DelbanCommand delban_command;
const DiffiCommand diffi_command;
const EffectCommand effect_command;
const EmoteCommand emote_command;
const EnemyCommand enemy_command;
const EnterCommand enter_command;
const ExitCommand exit_command;
constexpr StopCommand stop_eras("eras", Who::god);
const EraseCommand erase_command;
const FightbackCommand fightback_command;
const FollowCommand follow_command;
const ForceCommand force_command;
const GtellCommand gtell_command;
const GoldCommand gold_command;
const GoldenCommand golden_command;
const GroupCommand group_command;
const GargoyleCommand gargoyle_command;
const GgoldCommand ggold_command;
const GiveCommand give_command;
const GotoCommand goto_command;
const GodFlagCommand god_flag_command;
const GreatergodFlagCommand greatergod_flag_command;
const GreaterinvCommand greaterinv_command;
const GrolmCommand grolm_command;
const GrolminfoCommand grolminfo_command;
const GrolmstartCommand grolmstart_command;
const HelpCommand help_command;
const IgnoreCommand ignore_command;
const IignoreCommand iignore_command;
const IinfoCommand iinfo_command;
const ImpImmortalCommand imp_immortal_command;
const GodImmortalCommand god_immortal_command;
const ImpFlagCommand imp_flag_command;
const InfoCommand info_command;
const InitCommand init_command;
const InfraredCommand infrared_command;
const InvisibleCommand invisible_command;
const IpshowCommand ipshow_command;
const ItellCommand itell_command;
const KickCommand kick_command;
const LagCommand lag_command;
const LeaveCommand leave_command;
const LightCommand light_command;
const LookCommand look_command;
const LookdepotCommand lookdepot_command;
const LookinvCommand lookinv_command;
const LookequipCommand lookequip_command;
const LootingCommand looting_command;
const LowerCommand lower_command;
const LuckCommand luck_command;
const ListbanCommand listban_command;
const ListimpsCommand listimps_command;
const ListgoldenCommand listgolden_command;
const ListblackCommand listblack_command;
const MayhemCommand mayhem_command;
const MarkCommand mark_command;
const MeCommand me_command;
const MirrorCommand mirror_command;
const NoshoutCommand noshout_command;
const NostaffCommand nostaff_command;
const NotellCommand notell_command;
const NameCommand name_command;
const NodescCommand nodesc_command;
const NolistCommand nolist_command;
const NoluckCommand noluck_command;
const NowhoCommand nowho_command;
const NpclistCommand npclist_command;
constexpr StopCommand stop_passwor("passwor", Who::god);
const GodPasswordCommand god_password_command;
const PlayerPasswordCommand player_password_command;
const PohCommand poh_command;
const PolCommand pol_command;
const ProfCommand prof_command;
const GodPurpleCommand god_purple_command;
constexpr StopCommand stop_purpl("purpl", Who::not_god);
const PlayerPurpleCommand player_purple_command;
constexpr StopCommand stop_peras("peras", Who::god);
const PeraseCommand perase_command;
const PktcntCommand pktcnt_command;
const PktclCommand pktcl_command;
constexpr StopCommand stop_rac("rac", Who::anyone);
constexpr StopCommand stop_rais("rais", Who::anyone);
const RaiseCommand raise_command;
const RecallCommand recall_command;
const RespawnCommand respawn_command;
constexpr StopCommand stop_s("s", Who::anyone);
const ShoutCommand shout_command;
const SafeCommand safe_command;
const SaveCommand save_command;
const SeenCommand seen_command;
const SendCommand send_command;
const ShutupCommand shutup_command;
const SkillCommand skill_command;
const SkuaCommand skua_command;
const SlapCommand slap_command;
const SortCommand sort_command;
const SoulstoneCommand soulstone_command;
const SpeedyCommand speedy_command;
const SpellignoreCommand spellignore_command;
const SpriteCommand sprite_command;
const StellCommand stell_command;
const StatCommand stat_command;
const StaffFlagCommand staff_flag_command;
const StealCommand steal_command;
const SummonCommand summon_command;
const TellCommand tell_command;
const TavernCommand tavern_command;
const TempleCommand temple_command;
const ThrallCommand thrall_command;
const TimeCommand time_command;
const TinfoCommand tinfo_command;
constexpr StopCommand stop_u("u", Who::anyone);
const UniqueCommand unique_command;
const UsurpCommand usurp_command;
const StaffWhoCommand staff_who_command;
const PlayerWhoCommand player_who_command;
const WaveCommand wave_command;
const WithdrawCommand withdraw_command;
const WriteCommand write_command;

const ChatCommand *const commands[] = {&afk_command,
                                       &allow_command,
                                       &announce_command,
                                       &addban_command,
                                       &bow_command,
                                       &balance_command,
                                       &black_command,
                                       &build_command,
                                       &cap_command,
                                       &caution_command,
                                       &ccp_command,
                                       &closenemey_command,
                                       &create_command,
                                       &creator_flag_command,
                                       &deposit_command,
                                       &depot_command,
                                       &delban_command,
                                       &diffi_command,
                                       &effect_command,
                                       &emote_command,
                                       &enemy_command,
                                       &enter_command,
                                       &exit_command,
                                       &stop_eras,
                                       &erase_command,
                                       &fightback_command,
                                       &follow_command,
                                       &force_command,
                                       &gtell_command,
                                       &gold_command,
                                       &golden_command,
                                       &group_command,
                                       &gargoyle_command,
                                       &ggold_command,
                                       &give_command,
                                       &goto_command,
                                       &god_flag_command,
                                       &greatergod_flag_command,
                                       &greaterinv_command,
                                       &grolm_command,
                                       &grolminfo_command,
                                       &grolmstart_command,
                                       &help_command,
                                       &ignore_command,
                                       &iignore_command,
                                       &iinfo_command,
                                       &imp_immortal_command,
                                       &god_immortal_command,
                                       &imp_flag_command,
                                       &info_command,
                                       &init_command,
                                       &infrared_command,
                                       &invisible_command,
                                       &ipshow_command,
                                       &itell_command,
                                       &kick_command,
                                       &lag_command,
                                       &leave_command,
                                       &light_command,
                                       &look_command,
                                       &lookdepot_command,
                                       &lookinv_command,
                                       &lookequip_command,
                                       &looting_command,
                                       &lower_command,
                                       &luck_command,
                                       &listban_command,
                                       &listimps_command,
                                       &listgolden_command,
                                       &listblack_command,
                                       &mayhem_command,
                                       &mark_command,
                                       &me_command,
                                       &mirror_command,
                                       &noshout_command,
                                       &nostaff_command,
                                       &notell_command,
                                       &name_command,
                                       &nodesc_command,
                                       &nolist_command,
                                       &noluck_command,
                                       &nowho_command,
                                       &npclist_command,
                                       &stop_passwor,
                                       &god_password_command,
                                       &player_password_command,
                                       &poh_command,
                                       &pol_command,
                                       &prof_command,
                                       &god_purple_command,
                                       &stop_purpl,
                                       &player_purple_command,
                                       &stop_peras,
                                       &perase_command,
                                       &pktcnt_command,
                                       &pktcl_command,
                                       &stop_rac,
                                       &stop_rais,
                                       &raise_command,
                                       &recall_command,
                                       &respawn_command,
                                       &stop_s,
                                       &shout_command,
                                       &safe_command,
                                       &save_command,
                                       &seen_command,
                                       &send_command,
                                       &shutup_command,
                                       &skill_command,
                                       &skua_command,
                                       &slap_command,
                                       &sort_command,
                                       &soulstone_command,
                                       &speedy_command,
                                       &spellignore_command,
                                       &sprite_command,
                                       &stell_command,
                                       &stat_command,
                                       &staff_flag_command,
                                       &steal_command,
                                       &summon_command,
                                       &tell_command,
                                       &tavern_command,
                                       &temple_command,
                                       &thrall_command,
                                       &time_command,
                                       &tinfo_command,
                                       &stop_u,
                                       &unique_command,
                                       &usurp_command,
                                       &staff_who_command,
                                       &player_who_command,
                                       &wave_command,
                                       &withdraw_command,
                                       &write_command};

} // namespace

std::span<const ChatCommand *const> chat_commands()
{
    return commands;
}
