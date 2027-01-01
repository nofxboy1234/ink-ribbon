#include "world.h"
#include "world_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "world_map_data.h"

#define EPS 0.001f

static const ItemDef s_item_defs[ITEM_COUNT] = {
  [ITEM_SLS60] = {
    "SLS 60", "Handgun",
    "5-shot capacity 9mm handgun.\n"
    "Its smaller capacity allows\n"
    "for its small size, making\n"
    "it extremely easy to handle.",
    SHAPE_HANDGUN, 0xd49a3a, 0,
    true, true, false, 5, false, true, true
  },
  [ITEM_INK_RIBBON] = {
    "Ink Ribbon", "Key Item",
    "An ink ribbon.\n"
    "Required when using a Typewriter.",
    SHAPE_HEXAGON, 0x2e9e68, 0,
    false, false, false, 0, true, true, false
  },
  [ITEM_RED_HERB] = {
    "Red Herb", "Recovery Item",
    "A red herb native to the Arklay\n"
    "Mountains. It can't be used as is.",
    SHAPE_CROSS, 0xc93636, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_BLUE_HERB] = {
    "Blue Herb", "Recovery Item",
    "A blue herb native to the Arklay\n"
    "Mountains. It can be used to\n"
    "remove toxins from your body.",
    SHAPE_CROSS, 0x3672c9, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_MIXED_HERB] = {
    "Mixed Herb (R+B)", "Recovery Item",
    "This blend of 2 different herbs\n"
    "removes toxins, plus, it reduces\n"
    "damage taken and guards against\n"
    "poison for a short period.",
    SHAPE_CROSS, 0xc93636, 0x3672c9,
    false, false, true, 0, false, false, true
  },
  [ITEM_CUTTING_TOOL] = {
    "Cutting Tool", "Key Item",
    "A large work tool.",
    SHAPE_HEXAGON, 0xc43030, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_HAND_GRENADE] = {
    "Hand Grenade", "Sub-weapon",
    "A hand grenade that disperses\n"
    "lethal metal fragments and\n"
    "destroys its surroundings on\n"
    "detonation.",
    SHAPE_DIAMOND, 0xc76b2a, 0,
    true, false, false, 0, false, true, false
  },
  [ITEM_QUICKDRAW] = {
    "Quickdraw Army", "Handgun",
    "6-shot capacity .45 ACP,\n"
    "single-action handgun. Various\n"
    "customizations of this gun exist,\n"
    "each with their own name.",
    SHAPE_HANDGUN, 0xd49a3a, 0,
    true, true, false, 6, false, true, true
  },
  [ITEM_COURTYARD_KEY] = {
    "Courtyard Key", "Key Item",
    "The key to the police station's\n"
    "courtyard wire fence door.",
    SHAPE_HEXAGON, 0xd9c25f, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_LC_AMMO] = {
    "Large-caliber Handgun Ammo", "Ammo",
    ".45 ACP rounds for the M19 and\n"
    "Quickdraw Army handguns.\n"
    "They make shots much more\n"
    "powerful than normal rounds.",
    SHAPE_TRIANGLE, 0xd6b84c, 0,
    false, false, false, 0, true, true, true
  },
  [ITEM_SAMURAI_EDGE] = {
    "Samurai Edge (Albert Model)", "Handgun",
    "A custom Beretta 92F handgun\n"
    "modeled after Albert Wesker's\n"
    "weapon. Stored in the Item Box.",
    SHAPE_HANDGUN, 0xd49a3a, 0,
    true, true, false, 13, false, true, false
  },
  [ITEM_COMBAT_KNIFE] = {
    "Combat Knife", "Sub-weapon",
    "A sturdy combat knife used\n"
    "for self-defense and close\n"
    "quarters encounters.",
    SHAPE_DIAMOND, 0xc76b2a, 0,
    true, false, false, 0, false, false, false
  },
  [ITEM_FLAME_ROUNDS] = {
    "Flame Rounds", "Ammo",
    "Incendiary rounds for the\n"
    "GM 79 grenade launcher.",
    SHAPE_TRIANGLE, 0xd94a2b, 0,
    false, false, false, 0, true, true, true
  },
  [ITEM_WOODEN_BOARDS] = {
    "Wooden Boards", "Key Item",
    "Sturdy wooden boards used\n"
    "to barricade windows.",
    SHAPE_TRAPEZOID, 0x8f8068, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_ELECTRICAL_PART] = {
    "Electrical Part", "Material",
    "A small electrical component\n"
    "used to repair the main hall\n"
    "shutter.",
    SHAPE_SQUARE, 0x8f8068, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_SMG_AMMO] = {
    "SMG Ammo", "Ammo",
    "A box of 9mm rounds for\n"
    "submachine guns.",
    SHAPE_TRIANGLE, 0x6fa8d6, 0,
    false, false, false, 0, true, true, true
  },
  [ITEM_GUNPOWDER] = {
    "Gunpowder", "Material",
    "A canister of gunpowder.\n"
    "Can be combined to make ammo.",
    SHAPE_SQUARE, 0x8f8068, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_HG_GUNPOWDER_W] = {
    "High-Grade Gunpowder (White)", "Material",
    "A refined canister of white\n"
    "gunpowder. Can be combined\n"
    "to make powerful ammo.",
    SHAPE_SQUARE, 0xe8e8e0, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_FIRST_AID] = {
    "First Aid Spray", "Recovery Item",
    "An aerosol spray that treats\n"
    "injuries and restores health.",
    SHAPE_SQUARE, 0x46b96a, 0,
    false, false, true, 0, false, false, false
  },
  [ITEM_GREEN_HERB] = {
    "Green Herb", "Recovery Item",
    "A green herb native to the Arklay\n"
    "Mountains. It restores a small\n"
    "amount of health.",
    SHAPE_CROSS, 0x3fae5a, 0,
    false, false, true, 0, false, false, true
  },
  [ITEM_MIXED_HERB_GR] = {
    "Mixed Herb (G+R)", "Recovery Item",
    "A blend of green and red herbs.\n"
    "Restores more health.",
    SHAPE_CROSS, 0x3fae5a, 0xc93636,
    false, false, true, 0, false, false, true
  },
  [ITEM_MIXED_HERB_GB] = {
    "Mixed Herb (G+B)", "Recovery Item",
    "A blend of green and blue herbs.\n"
    "Restores health and removes toxins.",
    SHAPE_CROSS, 0x3fae5a, 0x3672c9,
    false, false, true, 0, false, false, true
  },
  [ITEM_MIXED_HERB_GRB] = {
    "Mixed Herb (G+R+B)", "Recovery Item",
    "All three herbs combined.\n"
    "Fully restores health and\n"
    "guards against toxins.",
    SHAPE_CROSS, 0x3fae5a, 0xc93636,
    false, false, true, 0, false, false, false
  },
  [ITEM_FLASH_GRENADE] = {
    "Flash Grenade", "Sub-weapon",
    "A grenade that emits a blinding\n"
    "flash of light on detonation.",
    SHAPE_DIAMOND, 0xd6d8da, 0,
    true, false, false, 0, false, true, false
  },
  [ITEM_KEY_CARD] = {
    "Key Card", "Key Item",
    "A magnetic key card used to\n"
    "open the weapons locker.",
    SHAPE_HEXAGON, 0x4f8fd6, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_SPADE_KEY] = {
    "Spade Key", "Key Item",
    "A key marked with a spade.\n"
    "Opens spade-marked doors.",
    SHAPE_HEXAGON, 0x4f8fd6, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_STATUE_ARM] = {
    "Statue's Left Arm", "Key Item",
    "The missing left arm of a\n"
    "statue. It holds a small item.",
    SHAPE_HEXAGON, 0xbfa76a, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_BEJEWELED_BOX] = {
    "Bejeweled Box", "Key Item",
    "An ornate box decorated with\n"
    "precious stones.",
    SHAPE_HEXAGON, 0xd4af37, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_SPEED_LOADER] = {
    "Speed Loader (SLS 60)", "Weapon Part",
    "A speed loader attachment for\n"
    "the SLS 60 handgun.",
    SHAPE_SQUARE, 0x9aa0a6, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_HIP_POUCH] = {
    "Hip Pouch", "Key Item",
    "A pouch that provides two\n"
    "additional inventory slots.",
    SHAPE_SQUARE, 0x6f6a58, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_GM79] = {
    "GM 79", "Weapon",
    "A 1-shot grenade launcher.\n"
    "Uses Flame Rounds.",
    SHAPE_HANDGUN, 0x6e7b58, 0,
    true, false, false, 1, false, true, true
  },
  [ITEM_ELECTRONIC_GADGET] = {
    "Electronic Gadget", "Key Item",
    "A small electronic device of\n"
    "unknown purpose.",
    SHAPE_SQUARE, 0x6f8f9f, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_MAP_1F] = {
    "Police Station 1F Map", "Key Item",
    "A map of the police station's\n"
    "first floor.",
    SHAPE_SQUARE, 0xd4cfa8, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_HIGH_CAP_MAG] = {
    "High-Capacity Mag. (JMB Hp3)", "Weapon Part",
    "An extended magazine for the\n"
    "JMB Hp3 handgun.",
    SHAPE_SQUARE, 0x8a8a8a, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_RED_BOOK] = {
    "Red Book", "Key Item",
    "A small red book.\n"
    "It appears to fit into\n"
    "the statue's missing arm.",
    SHAPE_SQUARE, 0xb82e2e, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_LEFT_ARM_BOOK] = {
    "Left Arm with Book", "Key Item",
    "The statue's left arm with\n"
    "the red book fitted inside.",
    SHAPE_HEXAGON, 0xc4483a, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_SCEPTER] = {
    "Scepter", "Key Item",
    "An ornate golden scepter.\n"
    "Something rattles inside.",
    SHAPE_HEXAGON, 0xd4af37, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_RED_JEWEL] = {
    "Red Jewel", "Key Item",
    "A gleaming red jewel\n"
    "extracted from the scepter.",
    SHAPE_DIAMOND, 0xd92838, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_STARS_BADGE] = {
    "S.T.A.R.S. Badge", "Key Item",
    "A S.T.A.R.S. team badge.\n"
    "It looks like it folds open.",
    SHAPE_HEXAGON, 0x4f8fd6, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_USB_DONGLE] = {
    "USB Dongle Key", "Key Item",
    "A USB dongle folded out\n"
    "from the S.T.A.R.S. badge.",
    SHAPE_HEXAGON, 0x58a8e8, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_MQ11] = {
    "MQ 11", "Weapon",
    "A compact submachine gun\n"
    "with a 24-round magazine.\n"
    "Uses SMG Ammo.",
    SHAPE_HANDGUN, 0x626c74, 0,
    true, false, false, 24, false, true, true
  },
  [ITEM_BATTERY] = {
    "Battery", "Key Item",
    "A sturdy battery.\n"
    "It could power a small\n"
    "electronic device.",
    SHAPE_SQUARE, 0xd6b23a, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_DETONATOR] = {
    "Detonator", "Key Item",
    "An electronic detonator.\n"
    "Capable of setting off\n"
    "explosive charges.",
    SHAPE_SQUARE, 0xc9422c, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_LION_MEDALLION] = {
    "Lion Medallion", "Key Item",
    "A medallion engraved with\n"
    "the figure of a lion.",
    SHAPE_HEXAGON, 0xd9b84a, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_UNICORN_MEDALLION] = {
    "Unicorn Medallion", "Key Item",
    "A medallion engraved with\n"
    "the figure of a unicorn.",
    SHAPE_HEXAGON, 0x9aa4b4, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_MAIDEN_MEDALLION] = {
    "Maiden Medallion", "Key Item",
    "A medallion engraved with\n"
    "the figure of a maiden.",
    SHAPE_HEXAGON, 0xc99c68, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_MAP_B1] = {
    "Police Station B1 Map", "Key Item",
    "A map of the police station's\n"
    "basement floor.",
    SHAPE_SQUARE, 0xd4cfa8, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_DIAMOND_KEY] = {
    "Diamond Key", "Key Item",
    "A key marked with a diamond.\n"
    "Opens diamond-marked doors.",
    SHAPE_HEXAGON, 0xe068b8, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_HEART_KEY] = {
    "Heart Key", "Key Item",
    "A key marked with a heart.\n"
    "Opens heart-marked doors.",
    SHAPE_HEXAGON, 0xe84852, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_JACK_HANDLE] = {
    "Mechanic Jack Handle", "Key Item",
    "A heavy handle for a\n"
    "library bookcase jack.",
    SHAPE_HEXAGON, 0xa8683a, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_LARGE_GEAR] = {
    "Large Gear", "Key Item",
    "A heavy cogwheel.\n"
    "It belongs in a clock\n"
    "tower mechanism.",
    SHAPE_HEXAGON, 0x8f8878, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_POWER_PART] = {
    "Electronic Part", "Key Item",
    "An electronic component\n"
    "used to power a panel.",
    SHAPE_SQUARE, 0x5fa8d3, 0,
    false, false, false, 0, true, true, false
  },
  [ITEM_GARAGE_CARD] = {
    "Parking Garage Key Card", "Key Item",
    "A key card for the parking\n"
    "garage exit gate.",
    SHAPE_HEXAGON, 0x48b878, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_VALVE_HANDLE] = {
    "Valve Handle", "Key Item",
    "A sturdy valve handle.\n"
    "It can shut off steam lines.",
    SHAPE_HEXAGON, 0xb8422e, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_MAP_UPPER] = {
    "Police Station Upper Floors Map", "Key Item",
    "A map of the police station's\n"
    "second and third floors.",
    SHAPE_SQUARE, 0xd4cfa8, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_PORTABLE_SAFE] = {
    "Portable Safe", "Key Item",
    "A small portable safe with a\n"
    "three-letter dial lock.",
    SHAPE_SQUARE, 0x6c757e, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_SPARE_KEY] = {
    "Spare Key", "Key Item",
    "A spare key for the locker\n"
    "control panel.",
    SHAPE_HEXAGON, 0xd9c25f, 0,
    false, false, false, 0, true, true, false
  },
  [ITEM_CAR_KEY] = {
    "Car Key", "Key Item",
    "A key to a police car.\n"
    "It has a trunk release button.",
    SHAPE_HEXAGON, 0x5aa8c8, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_JMB_HP3] = {
    "JMB Hp3", "Handgun",
    "A 13-round capacity 9mm\n"
    "handgun with a laser sight.",
    SHAPE_HANDGUN, 0xd49a3a, 0,
    true, true, false, 13, false, true, true
  },
  [ITEM_SHOULDER_STOCK] = {
    "Shoulder Stock (GM 79)", "Weapon Part",
    "A shoulder stock attachment\n"
    "for the GM 79 grenade launcher.",
    SHAPE_SQUARE, 0x7a5c44, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_GUNPOWDER_LARGE] = {
    "Gunpowder (Large)", "Material",
    "A large canister of gunpowder.\n"
    "Can be combined to make ammo.",
    SHAPE_SQUARE, 0x9c8b62, 0,
    false, false, false, 0, false, false, true
  },
  [ITEM_HP_ROUNDS] = {
    "High-Powered Rounds (SLS 60)", "Ammo",
    "High-powered rounds for the\n"
    "SLS 60 handgun.",
    SHAPE_TRIANGLE, 0xe08e38, 0,
    false, false, false, 0, true, true, true
  },
  [ITEM_SUPPRESSOR_MQ11] = {
    "Suppressor (MQ 11)", "Weapon Part",
    "A suppressor attachment for\n"
    "the MQ 11 submachine gun.",
    SHAPE_SQUARE, 0x646c74, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_LOVERS_RELIEF] = {
    "Lovers Relief", "Key Item",
    "A relief carving of two lovers.\n"
    "Something is hidden inside.",
    SHAPE_HEXAGON, 0xb88a5a, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_TIN_BOX] = {
    "Tin Storage Box", "Key Item",
    "A small tin storage box.\n"
    "It rattles when shaken.",
    SHAPE_SQUARE, 0x8c8e90, 0,
    false, false, false, 0, false, false, false
  },
  [ITEM_BOXED_ELEC_PART] = {
    "Boxed Electronic Part", "Key Item",
    "A boxed electronic component.\n"
    "It should power a panel.",
    SHAPE_SQUARE, 0x7c8a92, 0,
    false, false, false, 0, false, false, false
  },
};

const ItemDef *item_def(ItemId id) {
  if ((int)id < 0 || (int)id >= ITEM_COUNT) {
    return NULL;
  }
  return &s_item_defs[id];
}

static const FileDef s_file_defs[] = {
  {
    "Starter Note",
    "Police Station - Main Hall",
    "Claire,\n"
    "\n"
    "If you're reading this, I made it to the police station\n"
    "ahead of you. Something has gone terribly wrong in\n"
    "Raccoon City. The station is crawling with things that\n"
    "used to be people, and the roads out are blocked.\n"
    "\n"
    "I'm going to look for a way into the station's upper\n"
    "floors and find out what happened to the others. There's\n"
    "an old courtyard route through the cemetery that should\n"
    "get you inside. Watch the doors -- some of them are\n"
    "chained or locked, and ammunition is scarce.\n"
    "\n"
    "If we get separated, check every room carefully. Leave\n"
    "whatever you can spare in the Item Box, and use the\n"
    "typewriters to record your progress. You'll need an ink\n"
    "ribbon for each one.\n"
    "\n"
    "Stay safe. I'll find you.\n"
    "\n"
    "-- Leon"
  },
  {
    "Scrap of Paper",
    "Police Station - Guardroom",
    "Guardroom duty log -- night shift\n"
    "\n"
    "The chain on the south door is rusted solid. Maintenance\n"
    "left a cutting tool somewhere out by the east courtyard\n"
    "fence. Until it's cut, nobody gets in or out of this room\n"
    "without the key.\n"
    "\n"
    "The courtyard wire gate is kept locked as well. The key\n"
    "is hanging on the board in here -- don't lose it.\n"
    "\n"
    "If the power cuts out again, check the breaker panel in\n"
    "the basement corridor. One of the parts is missing."
  },
  {
    "Watchman's Diary",
    "Police Station - Watchman's Room",
    "I keep hearing scratching in the walls.\n"
    "\n"
    "The shutter to the break room hallway is jammed half\n"
    "open. Something came through it last night -- the floor\n"
    "was covered in ash. I boarded up the east doors and\n"
    "hoped it would stay on the other side.\n"
    "\n"
    "If you're reading this, take the knife from the wall and\n"
    "the flame rounds by the stairs. The typewriter in the\n"
    "break room still works. Save yourself the trouble and\n"
    "don't go down the basement stairs."
  },
  {
    "Officer's Notebook",
    "Police Station - 2F Main Hall",
    "Second floor patrol notes.\n"
    "\n"
    "The west stairwell leads up to the third floor and down\n"
    "to the first. The fire escape ends at the east balcony.\n"
    "\n"
    "The waiting room safe takes three numbers. The first\n"
    "floor shutter can be repaired with an electrical part.\n"
    "\n"
    "The statue in the main hall is missing its medallions."
  },
  {
    "Guide Pamphlet",
    "Police Station - 2F Waiting Room",
    "Welcome to the Raccoon Police Department.\n"
    "\n"
    "Visitors are asked to wait here until an officer escorts\n"
    "them. The library is locked to the public; a spade key\n"
    "is required for the main hall door.\n"
    "\n"
    "Please do not disturb the items in the display cases."
  },
  {
    "Operation Report",
    "Police Station - Operations Room",
    "Operations Room log.\n"
    "\n"
    "The main hall east shutter has been jammed in place since\n"
    "the incident. An electrical part is needed to restore the\n"
    "control panel.\n"
    "\n"
    "The back room is chained off. Use the cutting tool found\n"
    "in the east courtyard. There is also an old vault window\n"
    "leading back to the west hallway."
  },
  {
    "Medicinal Benefits of Herbs",
    "Police Station - Darkroom",
    "Field notes on herbal medicine.\n"
    "\n"
    "Green herbs restore health. Red herbs increase the\n"
    "strength of a mixture. Blue herbs neutralize toxins.\n"
    "\n"
    "Combine two herbs for a stronger effect, or all three\n"
    "for a powerful restorative."
  },
  {
    "Uses of Gunpowder",
    "Police Station - West Office",
    "Armory notes on gunpowder.\n"
    "\n"
    "Two canisters of ordinary gunpowder can be combined into\n"
    "large-caliber handgun ammunition.\n"
    "\n"
    "Mixing ordinary gunpowder with high-grade white gunpowder\n"
    "produces flame rounds. Two high-grade canisters produce\n"
    "submachine gun ammunition."
  },
  {
    "Rookie's First Assignment",
    "Police Station - West Office",
    "A rookie officer's first assignment sheet.\n"
    "\n"
    "Report to the West Office. The desk locks have two\n"
    "separate three-letter combinations. Solve both to open\n"
    "the concealed drawer.\n"
    "\n"
    "The office safe requires a three-step combination."
  },
  {
    "Portable Safe Instructions",
    "Police Station - 2F Shower Room",
    "Instructions for a portable dial lock.\n"
    "\n"
    "Rotate the three letter tumblers to form the code. The\n"
    "lockers in the shower room use a three-letter code.\n"
    "\n"
    "A careless guard wrote the letters near the stall."
  },
  {
    "S.T.A.R.S. Operations Memo",
    "Police Station - S.T.A.R.S. Office",
    "S.T.A.R.S. office security notice.\n"
    "\n"
    "The armory door is tied to the office terminal. A USB\n"
    "dongle key must be inserted into the PC to release the\n"
    "magnetic lock.\n"
    "\n"
    "The spare battery for the field equipment is stored in\n"
    "the supply cabinet."
  },
  {
    "Chief Irons' Orders",
    "Police Station - Chief's Office",
    "Internal memorandum.\n"
    "\n"
    "The express elevator links this office corridor with the\n"
    "parking garage control room below. Power has been cut to\n"
    "prevent unauthorized access.\n"
    "\n"
    "The roof water valve controls the fire suppression line\n"
    "near the east balcony."
  },
  {
    "Firing Range Log",
    "Police Station - Firing Range",
    "Range duty log.\n"
    "\n"
    "Machine gun magazines are kept in the back room. The\n"
    "back room door requires a diamond-marked key.\n"
    "\n"
    "The basement map is pinned near the shooting stalls."
  },
  {
    "Underground Maintenance Log",
    "Underground Facility - Operator's Room",
    "Facility maintenance notes.\n"
    "\n"
    "The ladders connect the upper and lower machinery rooms.\n"
    "The cargo elevator links the stair landing to the secret\n"
    "room above.\n"
    "\n"
    "A service ladder in this room leads up to the parking\n"
    "garage."
  },
  {
    "Clock Tower Note",
    "Police Station - 3F Clock Tower",
    "A note left beside the clock mechanism.\n"
    "\n"
    "The large gear was removed for repair. Once it is fitted,\n"
    "the mechanism should produce a spare electronic part.\n"
    "\n"
    "Do not force the gears."
  },
  {
    "Confiscation Report",
    "Police Station - Observation Room",
    "Confiscation report.\n"
    "\n"
    "Items seized from the S.T.A.R.S. armory were logged and stored\n"
    "in the 2F Waiting Room safe.\n"
    "\n"
    "The safe combination is: Left 6, Right 2, Left 11.\n"
    "\n"
    "Do not disclose the combination to unauthorized personnel."
  },
};

const FileDef *file_def(int id) {
  if (id < 0 || id >= (int)(sizeof(s_file_defs) / sizeof(s_file_defs[0]))) {
    return NULL;
  }
  return &s_file_defs[id];
}

int file_def_count(void) {
  return (int)(sizeof(s_file_defs) / sizeof(s_file_defs[0]));
}

const FileDef *world_file_def(const World *w, int id) {
  if (w && w->is_custom && id >= 0 && id < MAX_WORLD_FILES &&
      id < w->custom_file_count) {
    const FileDef *cf = &w->custom_files[id];
    if (cf->title && cf->title[0] != '\0') {
      return cf;
    }
  }
  return file_def(id);
}

int world_file_def_count(const World *w) {
  if (w && w->is_custom) {
    return w->custom_file_count;
  }
  return file_def_count();
}

/* ------------------------------------------------------------------ */
/* World setup helpers                                                 */
/* ------------------------------------------------------------------ */

static void setup_door(Door *d, int id, const char *name, float x, float y,
                       bool horizontal, float width, FloorId floor,
                       int room_a, int room_b, float reveal_radius,
                       bool auto_unlock, ItemId required_item) {
  memset(d, 0, sizeof(*d));
  d->id = id;
  d->name = name;
  d->x = x;
  d->y = y;
  d->horizontal = horizontal;
  d->width = width;
  d->floor = floor;
  d->room_a = room_a;
  d->room_b = room_b;
  d->state = DOOR_UNKNOWN;
  d->mark = DMARK_NONE;
  d->reveal_radius = reveal_radius;
  d->auto_unlock = auto_unlock;
  d->required_item = required_item;
}

static void set_door_gap(Door *d, bool horiz, float pos, float a0, float a1) {
  d->has_gap = true;
  d->gaps[0] = (Gap){ horiz, pos, a0, a1 };
  d->ngaps = 1;
}

static void setup_puzzle(PuzzleSpot *p, int id, PuzzleKind kind,
                         FloorId floor, int room_id, float x, float y,
                         const char *label) {
  memset(p, 0, sizeof(*p));
  p->id = id;
  p->kind = kind;
  p->floor = floor;
  p->room_id = room_id;
  p->x = x;
  p->y = y;
  p->label = label;
  p->code[0] = '\0';
  p->required_file = -1;
  p->required_item = ITEM_NONE;
  p->reward1 = ITEM_NONE;
  p->reward2 = ITEM_NONE;
}

#include "world_entities_data.h"

/* ------------------------------------------------------------------ */
/* Exact 4K Architectural Blueprint & Linear-Time 2D EDT              */
/* ------------------------------------------------------------------ */

#define RPD_OX    1768.0f
#define RPD_OY     460.0f
#define RPD_SCALE    2.75f
#define UG_OX     1768.0f
#define UG_OY      460.0f
#define UG_SCALE     3.4375f

static FloorBlueprint s_bp[FLOOR_COUNT];
static bool s_bp_loaded = false;
static bool s_bp_custom = false;
static bool s_coll_built = false;
static char s_custom_level_path[1024];

static float default_floor_scale(FloorId fl) {
  return (fl >= FLOOR_UG_LOWER) ? UG_SCALE : RPD_SCALE;
}

FloorBlueprint *world_bp_get(FloorId floor) {
  if ((int)floor < 0 || (int)floor >= FLOOR_COUNT) {
    return NULL;
  }
  return &s_bp[floor];
}

void world_bp_reset_all(void) {
  for (int f = 0; f < FLOOR_COUNT; f++) {
    free(s_bp[f].room_id);
    free(s_bp[f].flags);
    free(s_bp[f].coll_edt);
    s_bp[f].room_id = NULL;
    s_bp[f].flags = NULL;
    s_bp[f].coll_edt = NULL;
    s_bp[f].loaded = false;
    s_bp[f].bp_x0 = BP_X0;
    s_bp[f].bp_y0 = BP_Y0;
    s_bp[f].scale = default_floor_scale((FloorId)f);
  }
  s_bp_loaded = false;
  s_bp_custom = false;
  s_coll_built = false;
}

bool world_bp_prepare_custom_floor(FloorId floor, int bp_x0, int bp_y0,
                                   float scale) {
  if ((int)floor < 0 || (int)floor >= FLOOR_COUNT) {
    return false;
  }
  FloorBlueprint *bp = &s_bp[floor];
  free(bp->room_id);
  free(bp->flags);
  free(bp->coll_edt);
  size_t np = (size_t)BP_MAP_W * (size_t)BP_MAP_H;
  bp->room_id = (uint8_t *)calloc(np, 1);
  bp->flags = (uint8_t *)calloc(np, 1);
  bp->coll_edt = (uint8_t *)calloc(np, 1);
  if (!bp->room_id || !bp->flags || !bp->coll_edt) {
    free(bp->room_id);
    free(bp->flags);
    free(bp->coll_edt);
    bp->room_id = NULL;
    bp->flags = NULL;
    bp->coll_edt = NULL;
    bp->loaded = false;
    return false;
  }
  bp->bp_x0 = bp_x0;
  bp->bp_y0 = bp_y0;
  bp->scale = scale > 0.001f ? scale : default_floor_scale(floor);
  bp->loaded = true;
  s_bp_custom = true;
  return true;
}

void world_bp_commit_custom(void) {
  s_bp_loaded = true;
  s_bp_custom = true;
  s_coll_built = true;
}

void world_set_custom_level_path(const char *path) {
  if (!path) {
    s_custom_level_path[0] = '\0';
    return;
  }
  snprintf(s_custom_level_path, sizeof(s_custom_level_path), "%s", path);
}

const char *world_custom_level_path(void) {
  return s_custom_level_path;
}

static void world_to_bp(FloorId fl, float wx, float wy, float *bx, float *by) {
  const FloorBlueprint *bp = &s_bp[fl];
  float sc = bp->scale > 0.001f ? bp->scale : default_floor_scale(fl);
  *bx = wx * sc + (RPD_OX - (float)bp->bp_x0);
  *by = wy * sc + (RPD_OY - (float)bp->bp_y0);
}

void world_floor_bp_origin(FloorId floor, float *out_wx0, float *out_wy0,
                           float *out_ww, float *out_wh) {
  const FloorBlueprint *bp = &s_bp[floor];
  float sc = bp->scale > 0.001f ? bp->scale : default_floor_scale(floor);
  if (out_wx0) *out_wx0 = ((float)bp->bp_x0 - RPD_OX) / sc;
  if (out_wy0) *out_wy0 = ((float)bp->bp_y0 - RPD_OY) / sc;
  if (out_ww)  *out_ww  = (float)BP_MAP_W / sc;
  if (out_wh)  *out_wh  = (float)BP_MAP_H / sc;
}

/* 1D squared Euclidean distance transform (Felzenszwalb & Huttenlocher) */
static void edt_1d(const float *f, float *d, int n, int *v, float *z) {
  int k = 0;
  v[0] = 0;
  z[0] = -1e20f;
  z[1] = 1e20f;
  for (int q = 1; q < n; q++) {
    float s;
    for (;;) {
      int r = v[k];
      s = ((f[q] + (float)(q * q)) - (f[r] + (float)(r * r))) /
          (float)(2 * q - 2 * r);
      if (s <= z[k]) {
        k--;
      } else {
        break;
      }
    }
    k++;
    v[k] = q;
    z[k] = s;
    z[k + 1] = 1e20f;
  }
  k = 0;
  for (int q = 0; q < n; q++) {
    while (z[k + 1] < (float)q) {
      k++;
    }
    int dx = q - v[k];
    d[q] = (float)(dx * dx) + f[v[k]];
  }
}

static void compute_edt_2d_q4(const uint8_t *obs, uint8_t *out_q4,
                              int w, int h) {
  size_t np = (size_t)w * (size_t)h;
  float *grid = (float *)malloc(np * sizeof(float));
  int maxn = (w > h) ? w : h;
  float *f = (float *)malloc((size_t)maxn * sizeof(float));
  float *d = (float *)malloc((size_t)maxn * sizeof(float));
  int *v = (int *)malloc((size_t)maxn * sizeof(int));
  float *z = (float *)malloc((size_t)(maxn + 1) * sizeof(float));
  if (!grid || !f || !d || !v || !z) {
    free(grid); free(f); free(d); free(v); free(z);
    return;
  }
  const float INF = 1e12f;
  /* Vertical pass along columns */
  for (int x = 0; x < w; x++) {
    for (int y = 0; y < h; y++) {
      f[y] = obs[(size_t)y * (size_t)w + (size_t)x] ? 0.0f : INF;
    }
    edt_1d(f, d, h, v, z);
    for (int y = 0; y < h; y++) {
      grid[(size_t)y * (size_t)w + (size_t)x] = d[y];
    }
  }
  /* Horizontal pass along rows */
  for (int y = 0; y < h; y++) {
    float *row = &grid[(size_t)y * (size_t)w];
    edt_1d(row, d, w, v, z);
    uint8_t *dst = &out_q4[(size_t)y * (size_t)w];
    for (int x = 0; x < w; x++) {
      float dist = sqrtf(d[x]);
      int q = (int)(dist * 4.0f + 0.5f);
      if (q > 255) {
        q = 255;
      }
      dst[x] = (uint8_t)q;
    }
  }
  free(grid);
  free(f);
  free(d);
  free(v);
  free(z);
}

static uint32_t rd_u32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool load_irmap_file(void) {
  if (s_bp_loaded) {
    return true;
  }
  FILE *fp = fopen("assets/maps.irmap", "rb");
  if (!fp) {
    return false;
  }
  fseek(fp, 0, SEEK_END);
  long fsz = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (fsz < 28 + FLOOR_COUNT * 8) {
    fclose(fp);
    return false;
  }
  uint8_t *raw = (uint8_t *)malloc((size_t)fsz);
  if (!raw) {
    fclose(fp);
    return false;
  }
  if ((long)fread(raw, 1, (size_t)fsz, fp) != fsz) {
    free(raw);
    fclose(fp);
    return false;
  }
  fclose(fp);

  if (memcmp(raw, "IRMP", 4) != 0) {
    free(raw);
    return false;
  }
  uint32_t nfl = rd_u32(raw + 8);
  uint32_t mw = rd_u32(raw + 12);
  uint32_t mh = rd_u32(raw + 16);
  if (nfl != FLOOR_COUNT || mw != BP_MAP_W || mh != BP_MAP_H) {
    free(raw);
    return false;
  }

  size_t np = (size_t)BP_MAP_W * (size_t)BP_MAP_H;
  for (int fi = 0; fi < FLOOR_COUNT; fi++) {
    uint32_t off = rd_u32(raw + 28 + fi * 8);
    uint32_t sz = rd_u32(raw + 28 + fi * 8 + 4);
    if (off + sz > (uint32_t)fsz) {
      free(raw);
      return false;
    }
    s_bp[fi].room_id = (uint8_t *)malloc(np);
    s_bp[fi].flags = (uint8_t *)malloc(np);
    s_bp[fi].coll_edt = (uint8_t *)malloc(np);
    if (!s_bp[fi].room_id || !s_bp[fi].flags || !s_bp[fi].coll_edt) {
      free(raw);
      return false;
    }
    const uint8_t *p = raw + off;
    const uint8_t *end = p + sz;
    size_t pos = 0;
    while (p + 3 <= end && pos < np) {
      uint8_t cnt = p[0];
      uint8_t rv = p[1];
      uint8_t fv = p[2];
      p += 3;
      size_t n = (pos + cnt <= np) ? cnt : (np - pos);
      memset(s_bp[fi].room_id + pos, rv, n);
      memset(s_bp[fi].flags + pos, fv, n);
      pos += n;
    }
    s_bp[fi].loaded = true;
    s_bp[fi].bp_x0 = BP_X0;
    s_bp[fi].bp_y0 = BP_Y0;
    s_bp[fi].scale = default_floor_scale((FloorId)fi);
  }
  free(raw);
  s_bp_loaded = true;
  s_bp_custom = false;
  return true;
}

void world_build_coll_edt_internal(const World *w, FloorId fl) {
  FloorBlueprint *bp = &s_bp[fl];
  if (!bp->loaded) {
    return;
  }
  size_t np = (size_t)BP_MAP_W * (size_t)BP_MAP_H;
  uint8_t *solid = (uint8_t *)malloc(np);
  if (!solid) {
    return;
  }
  for (size_t i = 0; i < np; i++) {
    uint8_t rv = bp->room_id[i];
    bool is_decor = (bp->flags[i] & BP_WALL_DECOR) != 0;
    bool is_void = (rv == 0) ||
                   (rv <= w->room_count && w->rooms[rv - 1].outline_only);
    bool is_wall = (bp->flags[i] & BP_WALL_SOLID) != 0;
    solid[i] = (!is_decor && (is_void || is_wall)) ? 1u : 0u;
  }

  /* Carve ONLY exact passable doorway openings out of static solid mask!
   * Locked/unknown doors are blocked dynamically in world_circle_valid. */
  float sc = bp->scale > 0.001f ? bp->scale : default_floor_scale(fl);
  for (int i = 0; i < w->door_count; i++) {
    const Door *d = &w->doors[i];
    if (d->floor != fl || !d->has_gap) {
      continue;
    }
    float cx, cy;
    world_to_bp(fl, d->x, d->y, &cx, &cy);
    float hw = fmaxf(d->width * sc * 0.5f + 2.0f, 13.0f);
    float depth = 14.0f;
    int x0, x1, y0, y1;
    if (d->horizontal) {
      x0 = (int)floorf(cx - hw);
      x1 = (int)ceilf(cx + hw);
      y0 = (int)floorf(cy - depth);
      y1 = (int)ceilf(cy + depth);
    } else {
      x0 = (int)floorf(cx - depth);
      x1 = (int)ceilf(cx + depth);
      y0 = (int)floorf(cy - hw);
      y1 = (int)ceilf(cy + hw);
    }
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= BP_MAP_W) x1 = BP_MAP_W - 1;
    if (y1 >= BP_MAP_H) y1 = BP_MAP_H - 1;
    for (int y = y0; y <= y1; y++) {
      uint8_t *row = &solid[(size_t)y * (size_t)BP_MAP_W];
      for (int x = x0; x <= x1; x++) {
        row[x] = 0u;
      }
    }
  }

  compute_edt_2d_q4(solid, bp->coll_edt, BP_MAP_W, BP_MAP_H);
  free(solid);
}

bool world_floor_blueprint(FloorId floor, int *out_w, int *out_h,
                           const uint8_t **out_room_id,
                           const uint8_t **out_flags) {
  if ((int)floor < 0 || (int)floor >= FLOOR_COUNT || !s_bp[floor].loaded) {
    return false;
  }
  if (out_w) *out_w = BP_MAP_W;
  if (out_h) *out_h = BP_MAP_H;
  if (out_room_id) *out_room_id = s_bp[floor].room_id;
  if (out_flags) *out_flags = s_bp[floor].flags;
  return true;
}

static void world_init_floor_defaults(World *w) {
  static const char *names[FLOOR_COUNT] = {
    "B1", "1F", "2F", "3F", "4F", "UG Lower", "UG Middle", "UG Upper"
  };
  for (int f = 0; f < FLOOR_COUNT; f++) {
    w->floor_scales[f] = default_floor_scale((FloorId)f);
    w->floor_areas[f] = (int)floor_area((FloorId)f);
    w->floor_has_content[f] = false;
    snprintf(w->floor_names[f], sizeof(w->floor_names[f]), "%s", names[f]);
  }
}

static void world_init_builtin(World *w) {
  for (int i = 0; i < ROOM_COUNT; i++) {
    const RoomSpec *s = &g_room_specs[i];
    Room *r = &w->rooms[i];
    r->id = s->id;
    r->name = s->name;
    r->label = s->label;
    r->label_x = s->label_x;
    r->label_y = s->label_y;
    r->floor = s->floor;
    r->initially_revealed = s->initially_revealed;
    r->outline_only = s->outline_only;
    r->bx0 = s->bx0;
    r->by0 = s->by0;
    r->bx1 = s->bx1;
    r->by1 = s->by1;
    r->color_mode = 0;
    r->revealed = r->initially_revealed;
    r->reveal = r->revealed ? 1.0f : 0.0f;
    r->outlined = false;
    r->search_mix = 0.0f;
  }
  world_init_entities(w);
  w->room_count = ROOM_COUNT;
  w->door_count = DOOR_COUNT;
  w->item_count = WORLD_ITEM_COUNT;
  w->container_count = CONTAINER_COUNT;
  w->facility_count = FACILITY_COUNT;
  w->file_count = WORLD_FILE_COUNT;
  w->stair_count = STAIR_COUNT;
  w->stair_link_count = STAIR_LINK_COUNT;
  w->portal_count = PORTAL_COUNT;
  w->window_count = WINDOW_COUNT;
  w->puzzle_count = PUZZLE_COUNT;
  w->is_custom = false;
  w->start_floor = FLOOR_1F;
  w->start_x = PLAYER_START_X;
  w->start_y = PLAYER_START_Y;
  w->start_angle = 0.0f;
  for (int f = 0; f < FLOOR_COUNT; f++) {
    w->floor_has_content[f] = true;
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
    w->rooms[i].search_mix =
        world_room_uncollected(w, i) > 0 ? 1.0f : 0.0f;
  }
  if (s_bp_loaded && s_bp_custom) {
    world_bp_reset_all();
  }
  for (int f = 0; f < FLOOR_COUNT; f++) {
    s_bp[f].bp_x0 = BP_X0;
    s_bp[f].bp_y0 = BP_Y0;
    s_bp[f].scale = default_floor_scale((FloorId)f);
  }
  if (!s_bp_loaded) {
    load_irmap_file();
    s_coll_built = false;
  }
  if (s_bp_loaded && !s_coll_built) {
    for (int f = 0; f < FLOOR_COUNT; f++) {
      world_build_coll_edt_internal(w, (FloorId)f);
    }
    s_coll_built = true;
  }
}

void world_init(World *w) {
  memset(w, 0, sizeof(*w));
  world_init_floor_defaults(w);
  if (s_custom_level_path[0] != '\0') {
    if (world_init_from_json(w, s_custom_level_path)) {
      return;
    }
    memset(w, 0, sizeof(*w));
    world_init_floor_defaults(w);
    world_bp_reset_all();
  }
  world_init_builtin(w);
}

int world_room_uncollected(const World *w, int room_id) {
  int n = 0;
  for (int i = 0; i < w->item_count; i++) {
    if (!w->items[i].collected && w->items[i].room_id == room_id) {
      n++;
    }
  }
  for (int i = 0; i < w->puzzle_count; i++) {
    const PuzzleSpot *p = &w->puzzles[i];
    if (!p->solved && p->room_id == room_id &&
        (p->kind == PUZ_DIAL || p->kind == PUZ_SAFE ||
         p->kind == PUZ_KEYCARD)) {
      n++;
    }
  }
  return n;
}

/* ------------------------------------------------------------------ */
/* Exact 4K room lookup & bulletproof EDT collision                    */
/* ------------------------------------------------------------------ */

#define DOOR_PASSAGE_REACH 12.0f

static int exact_room_at(const World *w, FloorId floor, float x, float y) {
  if ((int)floor < 0 || (int)floor >= FLOOR_COUNT || !s_bp[floor].loaded) {
    return -1;
  }
  float bx, by;
  world_to_bp(floor, x, y, &bx, &by);
  int ix = (int)floorf(bx + 0.5f);
  int iy = (int)floorf(by + 0.5f);
  if (ix < 0 || ix >= BP_MAP_W || iy < 0 || iy >= BP_MAP_H) {
    return -1;
  }
  uint8_t rv = s_bp[floor].room_id[(size_t)iy * (size_t)BP_MAP_W + (size_t)ix];
  if (rv > 0 && rv <= w->room_count && !w->rooms[rv - 1].outline_only) {
    return (int)(rv - 1);
  }
  return -1;
}

static bool in_unlocked_door_passage(const World *w, FloorId floor,
                                     float x, float y) {
  for (int i = 0; i < w->door_count; i++) {
    const Door *d = &w->doors[i];
    if (d->floor != floor || d->state != DOOR_UNLOCKED || !d->has_gap) {
      continue;
    }
    for (int gi = 0; gi < d->ngaps; gi++) {
      const Gap *g = &d->gaps[gi];
      if (g->horiz) {
        if (x >= g->a0 - EPS && x <= g->a1 + EPS &&
            fabsf(y - g->pos) <= DOOR_PASSAGE_REACH) {
          return true;
        }
      } else {
        if (y >= g->a0 - EPS && y <= g->a1 + EPS &&
            fabsf(x - g->pos) <= DOOR_PASSAGE_REACH) {
          return true;
        }
      }
    }
  }
  return false;
}

int world_room_at(const World *w, FloorId floor, float x, float y) {
  int room = exact_room_at(w, floor, x, y);
  if (room >= 0) {
    return room;
  }
  for (int i = 0; i < w->door_count; i++) {
    const Door *d = &w->doors[i];
    if (d->floor != floor || d->state != DOOR_UNLOCKED || !d->has_gap) {
      continue;
    }
    for (int gi = 0; gi < d->ngaps; gi++) {
      const Gap *g = &d->gaps[gi];
      bool inside = g->horiz
                        ? (x >= g->a0 - EPS && x <= g->a1 + EPS &&
                           fabsf(y - g->pos) <= DOOR_PASSAGE_REACH)
                        : (y >= g->a0 - EPS && y <= g->a1 + EPS &&
                           fabsf(x - g->pos) <= DOOR_PASSAGE_REACH);
      if (!inside) {
        continue;
      }
      if (d->room_a >= 0 && d->room_a < w->room_count &&
          !w->rooms[d->room_a].outline_only) {
        return d->room_a;
      }
      if (d->room_b >= 0 && d->room_b < w->room_count &&
          !w->rooms[d->room_b].outline_only) {
        return d->room_b;
      }
    }
  }
  return -1;
}

bool world_in_walkable(const World *w, FloorId floor, float x, float y) {
  if (exact_room_at(w, floor, x, y) >= 0) {
    return true;
  }
  return in_unlocked_door_passage(w, floor, x, y);
}

static float sample_edt_px(FloorId floor, float bx, float by) {
  const FloorBlueprint *bp = &s_bp[floor];
  if (!bp->loaded || bx < 0.0f || by < 0.0f ||
      bx >= (float)(BP_MAP_W - 1) || by >= (float)(BP_MAP_H - 1)) {
    return 0.0f;
  }
  int x0 = (int)bx;
  int y0 = (int)by;
  float fx = bx - (float)x0;
  float fy = by - (float)y0;
  const uint8_t *r0 = &bp->coll_edt[(size_t)y0 * (size_t)BP_MAP_W + (size_t)x0];
  const uint8_t *r1 = r0 + BP_MAP_W;
  float v00 = (float)r0[0];
  float v10 = (float)r0[1];
  float v01 = (float)r1[0];
  float v11 = (float)r1[1];
  float top = v00 + (v10 - v00) * fx;
  float bot = v01 + (v11 - v01) * fx;
  return (top + (bot - top) * fy) * 0.25f;
}

/* Dynamic obstacles only (closed doors + containers).
 * All static walls & void boundaries are enforced 100% exactly by coll_edt! */
int world_build_collision(const World *w, FloorId floor, const Door *doors,
                          WallSeg *out, int max_walls) {
  int n = 0;
  for (int i = 0; i < w->container_count && n + 4 <= max_walls; i++) {
    const Container *c = &w->containers[i];
    if (c->floor != floor) {
      continue;
    }
    out[n++] = (WallSeg){ c->x0, c->y0, c->x1, c->y0, 0 };
    out[n++] = (WallSeg){ c->x1, c->y0, c->x1, c->y1, 0 };
    out[n++] = (WallSeg){ c->x0, c->y1, c->x1, c->y1, 0 };
    out[n++] = (WallSeg){ c->x0, c->y0, c->x0, c->y1, 0 };
  }
  for (int i = 0; i < w->door_count; i++) {
    const Door *d = &doors[i];
    if (d->floor != floor || !d->has_gap || d->state == DOOR_UNLOCKED) {
      continue;
    }
    for (int gi = 0; gi < d->ngaps; gi++) {
      const Gap *g = &d->gaps[gi];
      if (n >= max_walls) {
        break;
      }
      if (g->horiz) {
        out[n++] = (WallSeg){ g->a0, g->pos, g->a1, g->pos, 0 };
      } else {
        out[n++] = (WallSeg){ g->pos, g->a0, g->pos, g->a1, 0 };
      }
    }
  }
  return n;
}

static bool circle_hits_wall(const WallSeg *s, float x, float y, float r2) {
  float vx = s->x1 - s->x0;
  float vy = s->y1 - s->y0;
  float len2 = vx * vx + vy * vy;
  float t = len2 > 1e-6f
                ? ir_clampf(((x - s->x0) * vx + (y - s->y0) * vy) / len2,
                            0.0f, 1.0f)
                : 0.0f;
  float cx = s->x0 + vx * t;
  float cy = s->y0 + vy * t;
  float dx = x - cx;
  float dy = y - cy;
  return dx * dx + dy * dy < r2 - 1e-4f;
}

bool world_circle_valid(const World *w, FloorId floor, float x, float y,
                        float radius, const WallSeg *walls, int nwalls) {
  (void)w;
  if ((int)floor < 0 || (int)floor >= FLOOR_COUNT || !s_bp[floor].loaded) {
    return false;
  }
  float bx, by;
  world_to_bp(floor, x, y, &bx, &by);
  float sc = s_bp[floor].scale > 0.001f
                 ? s_bp[floor].scale : default_floor_scale(floor);
  float min_px = radius * sc - 0.35f;
  if (sample_edt_px(floor, bx, by) < min_px) {
    return false;
  }
  float r2 = radius * radius;
  for (int i = 0; i < nwalls; i++) {
    if (circle_hits_wall(&walls[i], x, y, r2)) {
      return false;
    }
  }
  return true;
}

bool world_move_circle(const World *w, FloorId floor, float *x, float *y,
                       float dx, float dy, float radius, const WallSeg *walls,
                       int nwalls, float *out_moved_x, float *out_moved_y) {
  float ox = *x, oy = *y;
  if (dx == 0.0f && dy == 0.0f) {
    if (out_moved_x) *out_moved_x = 0.0f;
    if (out_moved_y) *out_moved_y = 0.0f;
    return false;
  }
  if (world_circle_valid(w, floor, ox + dx, oy + dy, radius, walls, nwalls)) {
    *x = ox + dx;
    *y = oy + dy;
  } else {
    float best_x = ox, best_y = oy;
    float best_score = 0.0f;
    if (dx != 0.0f &&
        world_circle_valid(w, floor, ox + dx, oy, radius, walls, nwalls)) {
      best_x = ox + dx;
      best_y = oy;
      best_score = dx * dx;
    }
    if (dy != 0.0f &&
        world_circle_valid(w, floor, ox, oy + dy, radius, walls, nwalls)) {
      float score = dy * dy;
      if (score > best_score) {
        best_x = ox;
        best_y = oy + dy;
        best_score = score;
      }
    }
    /* Smooth EDT-gradient tangent sliding (glides cleanly along curves, 45-deg walls, octagons!) */
    float bx, by;
    world_to_bp(floor, ox + dx, oy + dy, &bx, &by);
    float gx = sample_edt_px(floor, bx + 1.5f, by) -
               sample_edt_px(floor, bx - 1.5f, by);
    float gy = sample_edt_px(floor, bx, by + 1.5f) -
               sample_edt_px(floor, bx, by - 1.5f);
    float glen = sqrtf(gx * gx + gy * gy);
    if (glen > 1e-4f) {
      float nx_n = gx / glen;
      float ny_n = gy / glen;
      float tx = -ny_n;
      float ty = nx_n;
      float proj = dx * tx + dy * ty;
      if (fabsf(proj) > 1e-5f) {
        float cand_x = ox + tx * proj;
        float cand_y = oy + ty * proj;
        float sc = proj * proj;
        if (sc > best_score + 1e-8f &&
            world_circle_valid(w, floor, cand_x, cand_y, radius, walls, nwalls)) {
          best_x = cand_x;
          best_y = cand_y;
          best_score = sc;
        } else if (sc > best_score + 1e-8f &&
                   world_circle_valid(w, floor, cand_x + nx_n * 0.12f,
                                      cand_y + ny_n * 0.12f, radius, walls, nwalls)) {
          best_x = cand_x + nx_n * 0.12f;
          best_y = cand_y + ny_n * 0.12f;
          best_score = sc;
        }
      }
    }
    /* Also slide cleanly along dynamic segments (closed doors & containers) */
    float pad = radius + sqrtf(dx * dx + dy * dy) + 1.0f;
    float minx = ir_minf(ox, ox + dx) - pad;
    float maxx = ir_maxf(ox, ox + dx) + pad;
    float miny = ir_minf(oy, oy + dy) - pad;
    float maxy = ir_maxf(oy, oy + dy) + pad;
    for (int i = 0; i < nwalls; i++) {
      const WallSeg *s = &walls[i];
      if (ir_maxf(s->x0, s->x1) < minx || ir_minf(s->x0, s->x1) > maxx ||
          ir_maxf(s->y0, s->y1) < miny || ir_minf(s->y0, s->y1) > maxy) {
        continue;
      }
      float vx = s->x1 - s->x0;
      float vy = s->y1 - s->y0;
      float len = sqrtf(vx * vx + vy * vy);
      if (len < 1e-5f) {
        continue;
      }
      float tx = vx / len;
      float ty = vy / len;
      float proj = dx * tx + dy * ty;
      if (fabsf(proj) < 1e-5f) {
        continue;
      }
      float nx = ox + tx * proj;
      float ny = oy + ty * proj;
      float mvx = nx - ox;
      float mvy = ny - oy;
      float score = mvx * mvx + mvy * mvy;
      if (score <= best_score + 1e-8f) {
        continue;
      }
      if (world_circle_valid(w, floor, nx, ny, radius, walls, nwalls)) {
        best_x = nx;
        best_y = ny;
        best_score = score;
      }
    }
    if (best_score > 0.0f) {
      *x = best_x;
      *y = best_y;
    }
  }
  if (out_moved_x) *out_moved_x = *x - ox;
  if (out_moved_y) *out_moved_y = *y - oy;
  return (*x != ox) || (*y != oy);
}
