#ifndef OB64_GAME_RESIDENT_NAMES_H
#define OB64_GAME_RESIDENT_NAMES_H

#include "common/types.h"

typedef struct { u32 key[3]; } NameResourceKeys;

/* The retained tail following the inventory switch starts with the three
 * resource keys. Each text field includes its terminator and word padding. */
typedef struct ResidentNames {
    NameResourceKeys resources;

    char blank_empty[4];
    char class_death_bahamut[20]; /* Death Bahamut */
    char class_danika[8]; /* Danika */
    char class_danika_normal[20]; /* Danika(normal) */
    char class_commoner_female[20]; /* Commoner(female) */
    char class_commoner_male[20]; /* Commoner(male) */
    char class_elderly_man[12]; /* Elderly Man */
    char class_barkeep[8]; /* Barkeep */
    char class_daemon[8]; /* Daemon */
    char class_knight_templar[20]; /* Knight Templar */
    char class_gatekeeper[12]; /* Gatekeeper */
    char class_superior_knight[20]; /* Superior Knight */
    char class_vanity[8]; /* Vanity */
    char class_temple_command[20]; /* Temple Command */
    char class_death_templar[16]; /* Death Templar */
    char class_flail_monarch[16]; /* Flail Monarch */
    char class_special_class[16]; /* Special Class */
    char class_dark_prince[12]; /* Dark Prince */
    char class_overlord[12]; /* Overlord */
    char class_solidblade[12]; /* Solidblade */
    char class_grappler[12]; /* Grappler */
    char class_warlock[8]; /* Warlock */
    char class_lord[8]; /* Lord */
    char class_rune_knight[12]; /* Rune Knight */
    char class_blaze_knight[16]; /* Blaze Knight */
    char class_warrior[8]; /* Warrior */
    char class_general[8]; /* General */
    char class_vanguard[12]; /* Vanguard */
    char class_gladiator[12]; /* Gladiator */
    char class_baldr_golem[12]; /* Baldr Golem */
    char class_stone_golem[12]; /* Stone Golem */
    char class_golem[8]; /* Golem */
    char class_giant[8]; /* Giant */
    char class_cerberus[12]; /* Cerberus */
    char class_hellhound[12]; /* Hellhound */
    char class_sphinx[8]; /* Sphinx */
    char class_cockatrice[12]; /* Cockatrice */
    char class_opinincus[12]; /* Opinincus */
    char class_griffin[8]; /* Griffin */
    char class_wyvern[8]; /* Wyvern */
    char class_wyrm[8]; /* Wyrm */
    char class_tiamat[8]; /* Tiamat */
    char class_bahamut[8]; /* Bahamut */
    char class_hydra[8]; /* Hydra */
    char class_ahzi_dahaka[12]; /* Ahzi Dahaka */
    char class_flarebrass[12]; /* Flarebrass */
    char class_quetzalcoatl[16]; /* Quetzalcoatl */
    char class_black_dragon[16]; /* Black Dragon */
    char class_platinum_dragon[20]; /* Platinum Dragon */
    char class_blue_dragon[12]; /* Blue Dragon */
    char class_earth_dragon[16]; /* Earth Dragon */
    char class_red_dragon[12]; /* Red Dragon */
    char class_thunder_dragon[20]; /* Thunder Dragon */
    char class_young_dragon[16]; /* Young Dragon */
    char class_ogre[8]; /* Ogre */
    char class_saturos[8]; /* Saturos */
    char class_goblin[8]; /* Goblin */
    char class_gremlin[8]; /* Gremlin */
    char class_faerie[8]; /* Faerie */
    char class_pumpkinhead[12]; /* Pumpkinhead */
    char class_gorgon[8]; /* Gorgon */
    char class_ghost[8]; /* Ghost */
    char class_skeleton[12]; /* Skeleton */
    char class_zombie[8]; /* Zombie */
    char class_vampire[8]; /* Vampire */
    char class_werewolf[12]; /* Werewolf */
    char class_raven[8]; /* Raven */
    char class_vultan[8]; /* Vultan */
    char class_hawkman[8]; /* Hawkman */
    char class_lich[8]; /* Lich */
    char class_seraph[8]; /* Seraph */
    char class_angel_knight[16]; /* Angel Knight */
    char class_centurion[12]; /* Centurion */
    char class_princess[12]; /* Princess */
    char class_priest[8]; /* Priest */
    char class_siren[8]; /* Siren */
    char class_freya[8]; /* Freya */
    char class_dragon_master[20]; /* Dragon Master */
    char class_diana[8]; /* Diana */
    char class_archmage[12]; /* Archmage */
    char class_ninja_master[16]; /* Ninja Master */
    char class_enchanter[12]; /* Enchanter */
    char class_beast_master[16]; /* Beast Master */
    char class_cataphract[12]; /* Cataphract */
    char class_sword_master[16]; /* Sword Master */
    char class_black_knight[16]; /* Black Knight */
    char class_dragoon[8]; /* Dragoon */
    char class_paladin[8]; /* Paladin */
    char class_cleric[8]; /* Cleric */
    char class_sorceress[12]; /* Sorceress */
    char class_witch[8]; /* Witch */
    char class_valkyrie[12]; /* Valkyrie */
    char class_dragon_tamer[16]; /* Dragon Tamer */
    char class_archer[8]; /* Archer */
    char class_wizard[8]; /* Wizard */
    char class_ninja[8]; /* Ninja */
    char class_doll_master[12]; /* Doll Master */
    char class_beast_tamer[12]; /* Beast Tamer */
    char class_phalanx[8]; /* Phalanx */
    char class_fencer[8]; /* Fencer */
    char class_berserker[12]; /* Berserker */
    char class_knight[8]; /* Knight */
    char class_amazon[8]; /* Amazon */
    char class_lycanthrope[12]; /* Lycanthrope */
    char class_fighter[8]; /* Fighter */
    char class_soldier[8]; /* Soldier */
    char class_none[8]; /* None */

    char dash_attack[4];
    char dash_equipment[4];

    char item_pedra_of_bane[20]; /* Pedra of Bane */
    char item_pedra_of_virtue[20]; /* Pedra of Virtue */
    char item_pedra_of_water[20]; /* Pedra of Water */
    char item_pedra_of_earth[20]; /* Pedra of Earth */
    char item_pedra_of_flame[20]; /* Pedra of Flame */
    char item_pedra_of_wind[20]; /* Pedra of Wind */
    char item_letter_from_gelda[24]; /* Letter from Gelda */
    char item_package_for_gelda[24]; /* Package for Gelda */
    char item_dark_invitation[20]; /* Dark Invitation */
    char item_dragons_scale[20]; /* Dragon's Scale */
    char item_bolt_of_silk[16]; /* Bolt of Silk */
    char item_condrite[12]; /* Condrite */
    char item_letter_from_father[24]; /* Letter from Father */
    char item_charge_horn[12]; /* Charge Horn */
    char item_mastabas_barrier[24]; /* Mastaba's Barrier */
    char item_manual_of_warfare[24]; /* Manual of Warfare */
    char item_figurine_of_sleipnir[24]; /* Figurine of Sleipnir */
    char item_censer_of_repose[20]; /* Censer of Repose */
    char item_marching_baton[20]; /* Marching Baton */
    char item_ansate_cross[16]; /* Ansate Cross */
    char item_medal_of_vigor[16]; /* Medal of Vigor */
    char item_love_and_peace[20]; /* Love and Peace */
    char item_dowsing_rod[12]; /* Dowsing Rod */
    char item_silver_hourglass[20]; /* Silver Hourglass */
    char item_flag_of_unity[16]; /* Flag of Unity */
    char item_goblet_of_destiny[24]; /* Goblet of Destiny */
    char item_urn_of_chaos[16]; /* Urn of Chaos */
    char item_scroll_of_discipline[24]; /* Scroll of Discipline */
    char item_crystal_of_precision[24]; /* Crystal of Precision */
    char item_stone_of_quickness[24]; /* Stone of Quickness */
    char item_mirror_of_soul[16]; /* Mirror of Soul */
    char item_crown_of_intellect[24]; /* Crown of Intellect */
    char item_bracer_of_protection[24]; /* Bracer of Protection */
    char item_sword_emblem[16]; /* Sword Emblem */
    char item_cup_of_life[12]; /* Cup of Life */
    char item_champion_statuette[24]; /* Champion Statuette */
    char item_quit_gate[12]; /* Quit Gate */
    char item_altar_of_resurrection[28]; /* Altar of Resurrection */
    char item_revive_stone[16]; /* Revive Stone */
    char item_angel_fruit[12]; /* Angel Fruit */
    char item_power_fruit[12]; /* Power Fruit */
    char item_heal_pack[12]; /* Heal Pack */
    char item_heal_seed[12]; /* Heal Seed */
    char item_heal_leaf[12]; /* Heal Leaf */
    char item_none[8]; /* None */
    char dash_item_end[4]; /* Dash used by the fixed character name table. */
} ResidentNames;

typedef char ResidentNames_size[(sizeof(ResidentNames) == 0x81C) ? 1 : -1];
extern const ResidentNames g_resident_names;

#endif
