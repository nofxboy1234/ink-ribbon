#include "world.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define EPS 0.001f

/* ------------------------------------------------------------------ */
/* Metadata tables                                                     */
/* ------------------------------------------------------------------ */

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

/* ------------------------------------------------------------------ */
/* Geometry utilities                                                  */
/* ------------------------------------------------------------------ */

static void add_rect(Room *r, float x0, float y0, float x1, float y1) {
  if (r->nrects >= MAX_ROOM_RECTS) {
    return;
  }
  Rect *rc = &r->rects[r->nrects++];
  rc->x0 = x0;
  rc->y0 = y0;
  rc->x1 = x1;
  rc->y1 = y1;
}

static void add_wall(Room *r, float x0, float y0, float x1, float y1,
                     int inward) {
  if (r->nwalls >= MAX_ROOM_WALLS) {
    return;
  }
  WallSeg *s = &r->walls[r->nwalls++];
  s->x0 = x0;
  s->y0 = y0;
  s->x1 = x1;
  s->y1 = y1;
  s->inward = (int8_t)inward;
}

static int sort_unique(float *a, int n) {
  for (int i = 1; i < n; i++) {
    float v = a[i];
    int j = i - 1;
    while (j >= 0 && a[j] > v) {
      a[j + 1] = a[j];
      j--;
    }
    a[j + 1] = v;
  }
  int m = 0;
  for (int i = 0; i < n; i++) {
    if (m == 0 || fabsf(a[i] - a[m - 1]) > EPS) {
      a[m++] = a[i];
    }
  }
  return m;
}

static bool rect_contains_pt(const Rect *r, float x, float y) {
  return x >= r->x0 - EPS && x <= r->x1 + EPS &&
         y >= r->y0 - EPS && y <= r->y1 + EPS;
}

/* Extract the perimeter of a union of axis-aligned rectangles. Internal
 * seams (and edges covered by overlapping rects of the same room) vanish. */
static void build_room_perimeter(Room *r) {
  float xs[2 * MAX_ROOM_RECTS];
  float ys[2 * MAX_ROOM_RECTS];
  int nx = 0, ny = 0;
  for (int i = 0; i < r->nrects; i++) {
    xs[nx++] = r->rects[i].x0;
    xs[nx++] = r->rects[i].x1;
    ys[ny++] = r->rects[i].y0;
    ys[ny++] = r->rects[i].y1;
  }
  nx = sort_unique(xs, nx);
  ny = sort_unique(ys, ny);
  bool inside[2 * MAX_ROOM_RECTS][2 * MAX_ROOM_RECTS];
  memset(inside, 0, sizeof(inside));
  for (int j = 0; j < ny - 1; j++) {
    for (int i = 0; i < nx - 1; i++) {
      float cx = (xs[i] + xs[i + 1]) * 0.5f;
      float cy = (ys[j] + ys[j + 1]) * 0.5f;
      bool in = false;
      for (int k = 0; k < r->nrects; k++) {
        if (rect_contains_pt(&r->rects[k], cx, cy)) {
          in = true;
          break;
        }
      }
      inside[j][i] = in;
    }
  }

  r->nwalls = 0;
  /* Horizontal boundaries */
  for (int j = 0; j < ny; j++) {
    for (int i = 0; i < nx - 1; i++) {
      bool above = (j > 0) ? inside[j - 1][i] : false;
      bool below = (j < ny - 1) ? inside[j][i] : false;
      if (above == below) {
        continue;
      }
      int inward = below ? 1 : -1;
      float x0 = xs[i], x1 = xs[i + 1], y = ys[j];
      if (r->nwalls > 0) {
        WallSeg *prev = &r->walls[r->nwalls - 1];
        if (fabsf(prev->y0 - y) < EPS && fabsf(prev->y1 - y) < EPS &&
            prev->inward == inward && fabsf(prev->x1 - x0) < EPS) {
          prev->x1 = x1;
          continue;
        }
      }
      add_wall(r, x0, y, x1, y, inward);
    }
  }
  /* Vertical boundaries */
  for (int i = 0; i < nx; i++) {
    for (int j = 0; j < ny - 1; j++) {
      bool left = (i > 0) ? inside[j][i - 1] : false;
      bool right = (i < nx - 1) ? inside[j][i] : false;
      if (left == right) {
        continue;
      }
      int inward = right ? 1 : -1;
      float y0 = ys[j], y1 = ys[j + 1], x = xs[i];
      if (r->nwalls > 0) {
        WallSeg *prev = &r->walls[r->nwalls - 1];
        if (fabsf(prev->x0 - x) < EPS && fabsf(prev->x1 - x) < EPS &&
            prev->inward == inward && fabsf(prev->y1 - y0) < EPS) {
          prev->y1 = y1;
          continue;
        }
      }
      add_wall(r, x, y0, x, y1, inward);
    }
  }
}

static void subtract_gap_from_walls(WallSeg *walls, int *n, const Gap *g) {
  WallSeg tmp[MAX_FLOOR_WALLS + 64];
  int m = 0;
  for (int i = 0; i < *n; i++) {
    WallSeg w = walls[i];
    bool horiz = fabsf(w.y0 - w.y1) < EPS;
    bool vertical = fabsf(w.x0 - w.x1) < EPS;
    if (g->horiz) {
      if (!horiz || fabsf(w.y0 - g->pos) > EPS) {
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = w;
        continue;
      }
      float a = ir_minf(w.x0, w.x1);
      float b = ir_maxf(w.x0, w.x1);
      if (b <= g->a0 + EPS || a >= g->a1 - EPS) {
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = w;
        continue;
      }
      if (a < g->a0 - EPS) {
        WallSeg p = w;
        p.x0 = a;
        p.x1 = g->a0;
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = p;
      }
      if (b > g->a1 + EPS) {
        WallSeg p = w;
        p.x0 = g->a1;
        p.x1 = b;
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = p;
      }
    } else {
      if (!vertical || fabsf(w.x0 - g->pos) > EPS) {
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = w;
        continue;
      }
      float a = ir_minf(w.y0, w.y1);
      float b = ir_maxf(w.y0, w.y1);
      if (b <= g->a0 + EPS || a >= g->a1 - EPS) {
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = w;
        continue;
      }
      if (a < g->a0 - EPS) {
        WallSeg p = w;
        p.y0 = a;
        p.y1 = g->a0;
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = p;
      }
      if (b > g->a1 + EPS) {
        WallSeg p = w;
        p.y0 = g->a1;
        p.y1 = b;
        if (m < MAX_FLOOR_WALLS + 64) tmp[m++] = p;
      }
    }
  }
  for (int i = 0; i < m; i++) {
    walls[i] = tmp[i];
  }
  *n = m;
}

static void trim_rounded_corners(Room *r) {
  r->nrender = 0;
  r->narcs = 0;
  for (int i = 0; i < r->nwalls; i++) {
    WallSeg w = r->walls[i];
    bool vertical = fabsf(w.x0 - w.x1) < EPS;
    bool horiz = fabsf(w.y0 - w.y1) < EPS;
    bool drop = false;
    /* Keep collision bounds intact, but omit the open-ended corridor/stub
     * end walls so those passages fade into darkness on the map. */
    if (r->id == 9 && vertical &&
        (fabsf(w.x0 - 212.0f) < EPS || fabsf(w.x0 - 405.0f) < EPS)) {
      drop = true;
    } else if (r->id == 11 && vertical && fabsf(w.x0 - 626.0f) < EPS) {
      drop = true;
    }
    if (r->id == 2) {
      if (vertical && fabsf(w.x0 - 212.0f) < EPS) {
        if (w.y1 > 386.0f) w.y1 = 386.0f;
      } else if (vertical && fabsf(w.x0 - 410.0f) < EPS) {
        if (w.y1 > 386.0f) w.y1 = 386.0f;
      } else if (horiz && fabsf(w.y0 - 393.0f) < EPS) {
        if (w.x0 < 219.0f) w.x0 = 219.0f;
        if (w.x1 > 403.0f) w.x1 = 403.0f;
      }
      if (vertical && w.y1 - w.y0 < EPS) drop = true;
      if (horiz && w.x1 - w.x0 < EPS) drop = true;
    } else if (r->id == 3) {
      if (horiz && fabsf(w.y0 - 374.0f) < EPS) {
        if (w.x1 > 639.0f) w.x1 = 639.0f;
      } else if (vertical && fabsf(w.x0 - 645.0f) < EPS) {
        if (w.y1 > 368.0f) w.y1 = 368.0f;
      }
      if (vertical && w.y1 - w.y0 < EPS) drop = true;
      if (horiz && w.x1 - w.x0 < EPS) drop = true;
    } else if (r->id == 32) {
      if (horiz && fabsf(w.y0 - 136.0f) < EPS) {
        drop = true;
      }
    }
    if (!drop && r->nrender < MAX_ROOM_WALLS) {
      r->render_walls[r->nrender++] = w;
    }
  }
  if (r->id == 2) {
    r->arcs[r->narcs++] = (ArcSeg){ 219.0f, 386.0f, 7.0f, (float)(M_PI * 0.5), (float)M_PI };
    r->arcs[r->narcs++] = (ArcSeg){ 403.0f, 386.0f, 7.0f, 0.0f, (float)(M_PI * 0.5) };
  } else if (r->id == 3) {
    r->arcs[r->narcs++] = (ArcSeg){ 639.0f, 368.0f, 6.0f, 0.0f, (float)(M_PI * 0.5) };
  }
}

/* ------------------------------------------------------------------ */
/* World initialization                                                */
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
  p->reward1 = ITEM_NONE;
  p->reward2 = ITEM_NONE;
}

void world_init(World *w) {
  memset(w, 0, sizeof(*w));

  struct RoomSpec {
    const char *name;
    const char *label;
    float lx, ly;
    FloorId floor;
    bool init_rev;
  };
  static const struct RoomSpec specs[ROOM_COUNT] = {
    { "Cemetery", NULL, 0, 0, FLOOR_1F, true },
    { "West Courtyard Alley", NULL, 0, 0, FLOOR_1F, false },
    { "Entrance", "Entrance", 316.0f, 360.0f, FLOOR_1F, true },
    { "East Yard", NULL, 0, 0, FLOOR_1F, false },
    { "Fire Escape", "Fire Escape", 616.0f, 206.0f, FLOOR_1F, false },
    { "East Hallway", NULL, 0, 0, FLOOR_1F, false },
    { "Watchman's Room", "Watchman's\nRoom", 573.0f, 198.0f, FLOOR_1F, false },
    { "Break Room Hallway", NULL, 0, 0, FLOOR_1F, false },
    { "Break Room", "Break Room", 604.0f, 92.0f, FLOOR_1F, false },
    { "Underground Passage", NULL, 0, 0, FLOOR_B1, false },
    { "Guardroom", "Guardroom", 306.0f, 352.0f, FLOOR_B1, false },
    { "Break Room Basement Corridor", NULL, 0, 0, FLOOR_B1, false },
    { "East Office", "East Office", 470.0f, 212.0f, FLOOR_1F, false },
    { "East Storage Alcove", NULL, 0, 0, FLOOR_1F, false },
    { "Press Room", "Press Room", 482.0f, 102.0f, FLOOR_1F, false },
    { "Bathroom", "Bathroom", 556.0f, 128.0f, FLOOR_1F, false },
    { "Main Hall", "Main Hall", 311.0f, 175.0f, FLOOR_1F, false },
    { "Reception", "Reception", 220.0f, 236.0f, FLOOR_1F, false },
    { "West Hallway", NULL, 0, 0, FLOOR_1F, false },
    { "Operations Room", "Operations Room", 76.0f, 56.0f, FLOOR_1F, false },
    { "Operations Back Room", NULL, 0, 0, FLOOR_1F, false },
    { "Safety Deposit Room", "Safety Deposit\nRoom", 158.0f, 64.0f, FLOOR_1F, false },
    { "Darkroom", "Dark-\nroom", 223.0f, 74.0f, FLOOR_1F, false },
    { "West Office", "West Office", 188.0f, 172.0f, FLOOR_1F, false },
    { "Records Room", "Records Room", 76.0f, 196.0f, FLOOR_1F, false },
    { "Observation Room", "Observation\nRoom", 397.0f, 90.0f, FLOOR_1F, false },
    { "Interrogation Room", "Interrogation\nRoom", 397.0f, 54.0f, FLOOR_1F, false },
    { "Boiler Room", "Boiler Room", 448.0f, -20.0f, FLOOR_1F, false },
    { "Fire Escape", "Fire Escape", 616.0f, 206.0f, FLOOR_2F, false },
    { "East Balcony", NULL, 0, 0, FLOOR_2F, false },
    { "Art Room", "Art Room", 530.0f, 178.0f, FLOOR_2F, false },
    { "Waiting Room", "Waiting Room", 432.0f, 202.0f, FLOOR_2F, false },
    { "Main Hall", "Main Hall", 311.0f, 175.0f, FLOOR_2F, false },
    { "2F West Stairwell", NULL, 0, 0, FLOOR_2F, false },
    { "Shower Room", "Shower Room", 132.0f, 24.0f, FLOOR_2F, false },
    { "3F West Stairwell", NULL, 0, 0, FLOOR_3F, false },
    { "3F West Corridor", NULL, 0, 0, FLOOR_3F, false },
    { "1F East North Hallway", NULL, 0, 0, FLOOR_1F, false },
    { "Boiler Courtyard", NULL, 0, 0, FLOOR_1F, false },
    { "Parking Garage", "Parking Garage", 248.0f, 198.0f, FLOOR_B1, false },
    { "Elevator Controls Room", "Elevator Controls\nRoom", 296.0f, 46.0f,
      FLOOR_B1, false },
    { "B1 Corridor", NULL, 0, 0, FLOOR_B1, false },
    { "Firing Range", "Firing Range", 424.0f, 92.0f, FLOOR_B1, false },
    { "Firing Range Back", NULL, 0, 0, FLOOR_B1, false },
    { "Kennel", "Kennel", 462.0f, 212.0f, FLOOR_B1, false },
    { "Morgue", "Morgue", 575.0f, 252.0f, FLOOR_B1, false },
    { "Generator Room", "Generator\nRoom", 582.0f, 142.0f, FLOOR_B1, false },
    { "Library", "Library", 176.0f, 134.0f, FLOOR_2F, false },
    { "Lounge", "Lounge", 156.0f, 220.0f, FLOOR_2F, false },
    { "2F West Corridor", NULL, 0, 0, FLOOR_2F, false },
    { "S.T.A.R.S. Office", "S.T.A.R.S.\nOffice", 97.0f, 152.0f, FLOOR_2F,
      false },
    { "Armory", "Armory", 97.0f, 85.0f, FLOOR_2F, false },
    { "Linen Room", "Linen\nRoom", 97.0f, 210.0f, FLOOR_2F, false },
    { "Chief's Office Corridor", NULL, 0, 0, FLOOR_2F, false },
    { "Chief's Office", "Chief's Office", 458.0f, 56.0f, FLOOR_2F, false },
    { "Private Collection Room", "Private Collection\nRoom", 432.0f, 156.0f,
      FLOOR_2F, false },
    { "Private Collection Back Room", NULL, 0, 0, FLOOR_2F, false },
    { "Roof", "Roof", 608.0f, 62.0f, FLOOR_2F, false },
    { "West Storage Room", "West Storage\nRoom", 86.0f, 106.0f, FLOOR_3F,
      false },
    { "Library", "Library", 176.0f, 128.0f, FLOOR_3F, false },
    { "Clock Tower", "Clock Tower", 174.0f, 222.0f, FLOOR_3F, false },
    { "Main Hall", "Main Hall", 311.0f, 165.0f, FLOOR_3F, false },
    { "East Storage Room", "East Storage\nRoom", 436.0f, 92.0f, FLOOR_3F,
      false },
    { "East Storage Back Room", NULL, 0, 0, FLOOR_3F, false },
    { "Balcony", "Balcony", 534.0f, 142.0f, FLOOR_3F, false },
    { "Secret Room", "Secret Room", 310.0f, 74.0f, FLOOR_UG_UPPER, false },
    { "Underground Stairs", "Underground\nStairs", 364.0f, 88.0f,
      FLOOR_UG_MIDDLE, false },
    { "Machinery Room", "Machinery Room", 196.0f, 122.0f, FLOOR_UG_MIDDLE,
      false },
    { "Machinery Room", "Machinery Room", 206.0f, 128.0f, FLOOR_UG_LOWER,
      false },
    { "Operator's Room", "Operator's\nRoom", 232.0f, 260.0f,
      FLOOR_UG_MIDDLE, false },
    { "Workers' Storage", "Workers'\nStorage", 404.0f, 92.0f,
      FLOOR_UG_LOWER, false },
  };

  for (int i = 0; i < ROOM_COUNT; i++) {
    Room *r = &w->rooms[i];
    r->id = i;
    r->name = specs[i].name;
    r->label = specs[i].label;
    r->label_x = specs[i].lx;
    r->label_y = specs[i].ly;
    r->floor = specs[i].floor;
    r->initially_revealed = specs[i].init_rev;
  }

  /* Room 0: Cemetery */
  add_rect(&w->rooms[0], 0, 266, 176, 345);
  add_rect(&w->rooms[0], 12, 345, 176, 374);
  /* Room 1: West Courtyard Alley */
  add_rect(&w->rooms[1], 176, 320, 276, 340);
  add_rect(&w->rooms[1], 176, 340, 212, 374);
  /* Room 2: Entrance */
  add_rect(&w->rooms[2], 276, 294, 346, 340);
  add_rect(&w->rooms[2], 212, 340, 410, 393);
  /* Room 3: East Yard */
  add_rect(&w->rooms[3], 346, 320, 410, 340);
  add_rect(&w->rooms[3], 410, 320, 587, 374);
  add_rect(&w->rooms[3], 587, 262, 645, 374);
  /* Room 4: Fire Escape 1F */
  add_rect(&w->rooms[4], 587, 192, 645, 262);
  /* Room 5: East Hallway */
  add_rect(&w->rooms[5], 374, 108, 406, 280);
  add_rect(&w->rooms[5], 406, 108, 422, 150);
  add_rect(&w->rooms[5], 406, 150, 538, 172);
  add_rect(&w->rooms[5], 516, 86, 538, 150);
  add_rect(&w->rooms[5], 538, 152, 556, 262);
  add_rect(&w->rooms[5], 535, 172, 538, 262);
  add_rect(&w->rooms[5], 556, 152, 582, 172);
  add_rect(&w->rooms[5], 556, 234, 587, 262);
  /* Room 6: Watchman's Room */
  add_rect(&w->rooms[6], 556, 172, 587, 234);
  /* Room 7: Break Room Hallway */
  add_rect(&w->rooms[7], 582, 22, 645, 72);
  add_rect(&w->rooms[7], 626, 72, 645, 192);
  add_rect(&w->rooms[7], 582, 140, 626, 192);
  /* Room 8: Break Room */
  add_rect(&w->rooms[8], 582, 72, 626, 140);
  /* Room 9: Underground Passage (B1) */
  add_rect(&w->rooms[9], 212, 320, 405, 340);
  /* Room 10: Guardroom (B1) */
  add_rect(&w->rooms[10], 290, 340, 334, 366);
  /* Room 11: Break Room Basement Corridor (B1) */
  add_rect(&w->rooms[11], 478, 22, 494, 104);
  add_rect(&w->rooms[11], 494, 22, 626, 38);

  /* 1F new rooms */
  add_rect(&w->rooms[12], 406, 172, 535, 258);
  add_rect(&w->rooms[13], 422, 108, 448, 150);
  add_rect(&w->rooms[14], 448, 52, 516, 150);
  add_rect(&w->rooms[15], 538, 114, 582, 152);
  add_rect(&w->rooms[16], 248, 38, 374, 294);
  add_rect(&w->rooms[17], 178, 212, 248, 266);
  add_rect(&w->rooms[18], 24, 2, 132, 22);
  add_rect(&w->rooms[18], 178, 2, 238, 38);
  add_rect(&w->rooms[18], 178, 38, 198, 116);
  add_rect(&w->rooms[18], 106, 22, 132, 152);
  add_rect(&w->rooms[18], 132, 116, 198, 152);
  add_rect(&w->rooms[18], 198, 122, 202, 152);
  add_rect(&w->rooms[18], 24, 22, 46, 266);
  add_rect(&w->rooms[18], 46, 244, 178, 266);
  add_rect(&w->rooms[18], 106, 152, 134, 244);
  add_rect(&w->rooms[19], 46, 22, 106, 98);
  add_rect(&w->rooms[20], 46, 98, 106, 148);
  add_rect(&w->rooms[21], 132, 14, 178, 116);
  add_rect(&w->rooms[22], 198, 38, 238, 122);
  add_rect(&w->rooms[23], 134, 152, 248, 204);
  add_rect(&w->rooms[23], 134, 204, 178, 244);
  add_rect(&w->rooms[24], 46, 148, 106, 244);
  add_rect(&w->rooms[25], 374, 70, 422, 108);
  add_rect(&w->rooms[26], 374, 32, 422, 70);
  add_rect(&w->rooms[27], 414, -52, 482, 10);

  /* 2F rooms */
  add_rect(&w->rooms[28], 587, 218, 602, 262);
  add_rect(&w->rooms[28], 602, 218, 645, 233);
  add_rect(&w->rooms[28], 631, 233, 645, 248);
  add_rect(&w->rooms[29], 474, 242, 587, 262);
  add_rect(&w->rooms[29], 568, 180, 587, 242);
  add_rect(&w->rooms[29], 587, 180, 645, 202);
  add_rect(&w->rooms[29], 612, 130, 645, 180);
  add_rect(&w->rooms[29], 474, 128, 496, 242);
  add_rect(&w->rooms[29], 496, 128, 542, 154);
  add_rect(&w->rooms[30], 496, 154, 560, 242);
  add_rect(&w->rooms[31], 392, 196, 474, 244);
  add_rect(&w->rooms[32], 240, 38, 392, 78);
  add_rect(&w->rooms[32], 240, 78, 256, 276);
  add_rect(&w->rooms[32], 374, 78, 392, 276);
  add_rect(&w->rooms[32], 256, 78, 278, 136);
  add_rect(&w->rooms[32], 352, 78, 374, 136);
  add_rect(&w->rooms[33], 168, 18, 186, 42);
  add_rect(&w->rooms[33], 210, 18, 226, 42);
  add_rect(&w->rooms[33], 96, 42, 240, 62);
  add_rect(&w->rooms[34], 24, 2, 168, 42);

  /* 3F rooms */
  add_rect(&w->rooms[35], 168, 4, 226, 18);
  add_rect(&w->rooms[35], 168, 18, 186, 42);
  add_rect(&w->rooms[35], 210, 18, 226, 42);
  add_rect(&w->rooms[35], 120, 42, 240, 62);
  add_rect(&w->rooms[35], 120, 4, 168, 32);
  add_rect(&w->rooms[35], 148, 32, 168, 42);
  add_rect(&w->rooms[36], 24, 4, 120, 26);
  add_rect(&w->rooms[36], 96, 26, 120, 62);
  add_rect(&w->rooms[36], 24, 26, 46, 164);
  add_rect(&w->rooms[36], 24, 164, 46, 266);
  add_rect(&w->rooms[36], 46, 246, 124, 266);

  /* 1F new rooms */
  add_rect(&w->rooms[37], 422, 32, 516, 52);
  add_rect(&w->rooms[37], 516, 28, 570, 86);
  add_rect(&w->rooms[37], 422, 52, 448, 108);
  add_rect(&w->rooms[38], 482, -52, 534, 28);
  add_rect(&w->rooms[38], 534, -12, 645, 22);

  /* B1 new rooms */
  add_rect(&w->rooms[39], 142, 112, 354, 282);
  add_rect(&w->rooms[39], 142, 282, 172, 294);
  add_rect(&w->rooms[39], 180, 72, 314, 112);
  add_rect(&w->rooms[40], 250, 8, 336, 72);
  add_rect(&w->rooms[40], 316, 72, 354, 112);
  add_rect(&w->rooms[41], 354, 132, 544, 156);
  add_rect(&w->rooms[41], 382, 156, 402, 290);
  add_rect(&w->rooms[41], 382, 272, 544, 290);
  add_rect(&w->rooms[41], 524, 156, 544, 290);
  add_rect(&w->rooms[41], 478, 104, 494, 132);
  add_rect(&w->rooms[42], 358, 52, 474, 132);
  add_rect(&w->rooms[43], 418, 26, 466, 52);
  add_rect(&w->rooms[44], 402, 160, 524, 272);
  add_rect(&w->rooms[45], 544, 216, 606, 290);
  add_rect(&w->rooms[46], 544, 86, 622, 196);

  /* 2F new rooms */
  add_rect(&w->rooms[47], 124, 62, 240, 204);
  add_rect(&w->rooms[48], 124, 204, 196, 266);
  add_rect(&w->rooms[49], 24, 42, 96, 62);
  add_rect(&w->rooms[49], 24, 62, 46, 266);
  add_rect(&w->rooms[49], 46, 62, 76, 92);
  add_rect(&w->rooms[49], 46, 248, 124, 266);
  add_rect(&w->rooms[50], 46, 92, 124, 216);
  add_rect(&w->rooms[51], 76, 62, 124, 92);
  add_rect(&w->rooms[52], 46, 216, 124, 248);
  add_rect(&w->rooms[53], 244, 4, 398, 38);
  add_rect(&w->rooms[53], 398, 4, 414, 136);
  add_rect(&w->rooms[53], 414, 96, 506, 118);
  add_rect(&w->rooms[54], 414, 28, 506, 96);
  add_rect(&w->rooms[55], 398, 136, 474, 196);
  add_rect(&w->rooms[56], 424, 118, 466, 136);
  add_rect(&w->rooms[57], 506, 26, 570, 128);
  add_rect(&w->rooms[57], 542, 114, 645, 130);
  add_rect(&w->rooms[57], 570, 6, 645, 114);
  add_rect(&w->rooms[57], 580, 130, 612, 180);

  /* 3F new rooms */
  add_rect(&w->rooms[58], 46, 42, 76, 62);
  add_rect(&w->rooms[58], 46, 62, 124, 234);
  add_rect(&w->rooms[59], 124, 62, 240, 80);
  add_rect(&w->rooms[59], 124, 80, 150, 204);
  add_rect(&w->rooms[59], 214, 80, 240, 204);
  add_rect(&w->rooms[59], 124, 184, 240, 204);
  add_rect(&w->rooms[59], 150, 120, 214, 134);
  add_rect(&w->rooms[60], 124, 204, 240, 274);
  add_rect(&w->rooms[61], 240, 38, 258, 276);
  add_rect(&w->rooms[61], 258, 246, 374, 276);
  add_rect(&w->rooms[61], 374, 38, 392, 276);
  add_rect(&w->rooms[62], 392, 48, 496, 136);
  add_rect(&w->rooms[63], 448, 136, 496, 182);
  add_rect(&w->rooms[64], 496, 20, 570, 104);
  add_rect(&w->rooms[64], 496, 104, 560, 168);

  /* Underground facility rooms */
  add_rect(&w->rooms[65], 296, 48, 324, 62);
  add_rect(&w->rooms[65], 286, 62, 334, 84);
  add_rect(&w->rooms[65], 296, 84, 324, 94);
  add_rect(&w->rooms[65], 302, 94, 318, 122);
  add_rect(&w->rooms[65], 334, 60, 356, 74);
  add_rect(&w->rooms[65], 338, 48, 356, 60);
  add_rect(&w->rooms[66], 340, 62, 390, 118);
  add_rect(&w->rooms[66], 390, 104, 422, 118);
  add_rect(&w->rooms[66], 410, 118, 422, 140);
  add_rect(&w->rooms[66], 284, 128, 410, 140);
  add_rect(&w->rooms[67], 142, 76, 254, 86);
  add_rect(&w->rooms[67], 210, 86, 222, 100);
  add_rect(&w->rooms[67], 142, 86, 154, 118);
  add_rect(&w->rooms[67], 140, 118, 158, 156);
  add_rect(&w->rooms[67], 140, 156, 236, 166);
  add_rect(&w->rooms[67], 224, 166, 236, 248);
  add_rect(&w->rooms[67], 258, 128, 284, 140);
  add_rect(&w->rooms[67], 258, 140, 274, 146);
  add_rect(&w->rooms[67], 258, 116, 270, 128);
  add_rect(&w->rooms[67], 264, 140, 274, 168);
  add_rect(&w->rooms[68], 154, 58, 176, 118);
  add_rect(&w->rooms[68], 176, 68, 190, 88);
  add_rect(&w->rooms[68], 168, 90, 224, 106);
  add_rect(&w->rooms[68], 224, 70, 262, 86);
  add_rect(&w->rooms[68], 248, 86, 262, 132);
  add_rect(&w->rooms[68], 224, 86, 236, 120);
  add_rect(&w->rooms[68], 224, 110, 248, 120);
  add_rect(&w->rooms[68], 154, 118, 168, 128);
  add_rect(&w->rooms[68], 136, 128, 162, 174);
  add_rect(&w->rooms[68], 162, 128, 186, 148);
  add_rect(&w->rooms[68], 172, 146, 206, 158);
  add_rect(&w->rooms[68], 194, 106, 224, 160);
  add_rect(&w->rooms[68], 212, 138, 248, 154);
  add_rect(&w->rooms[68], 248, 132, 286, 174);
  add_rect(&w->rooms[69], 214, 248, 250, 278);
  add_rect(&w->rooms[69], 238, 210, 250, 248);
  add_rect(&w->rooms[70], 340, 62, 390, 118);
  add_rect(&w->rooms[70], 390, 70, 418, 112);

  for (int i = 0; i < ROOM_COUNT; i++) {
    Room *r = &w->rooms[i];
    r->bx0 = 1e9f;
    r->by0 = 1e9f;
    r->bx1 = -1e9f;
    r->by1 = -1e9f;
    for (int k = 0; k < r->nrects; k++) {
      r->bx0 = ir_minf(r->bx0, r->rects[k].x0);
      r->by0 = ir_minf(r->by0, r->rects[k].y0);
      r->bx1 = ir_maxf(r->bx1, r->rects[k].x1);
      r->by1 = ir_maxf(r->by1, r->rects[k].y1);
    }
    build_room_perimeter(r);
    r->revealed = r->initially_revealed;
    r->reveal = r->initially_revealed ? 1.0f : 0.0f;
    r->outlined = false;
    r->search_mix = 0.0f;
  }

  /* Static open arches (subtracted from both sides). */
  static const struct {
    int room;
    Gap gap;
  } static_gaps[] = {
    { 0, { false, 176.0f, 320.0f, 348.0f } },
    { 1, { false, 176.0f, 320.0f, 348.0f } },
    { 16, { false, 248.0f, 228.0f, 250.0f } },
    { 17, { false, 248.0f, 228.0f, 250.0f } },
    { 5, { false, 422.0f, 122.0f, 136.0f } },
    { 13, { false, 422.0f, 122.0f, 136.0f } },
    { 5, { false, 582.0f, 152.0f, 172.0f } },
    { 7, { false, 582.0f, 152.0f, 172.0f } },
    { 25, { true, 70.0f, 388.0f, 404.0f } },
    { 26, { true, 70.0f, 388.0f, 404.0f } },
    { 32, { false, 240.0f, 42.0f, 62.0f } },
    { 33, { false, 240.0f, 42.0f, 62.0f } },
    { 33, { false, 96.0f, 42.0f, 62.0f } },
    { 49, { false, 96.0f, 42.0f, 62.0f } },
    { 32, { true, 78.0f, 278.0f, 352.0f } },
  };
  for (int g = 0; g < (int)(sizeof(static_gaps) / sizeof(static_gaps[0])); g++) {
    Room *r = &w->rooms[static_gaps[g].room];
    subtract_gap_from_walls(r->walls, &r->nwalls, &static_gaps[g].gap);
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
    trim_rounded_corners(&w->rooms[i]);
  }

  /* Doors 0..31 */
  setup_door(&w->doors[0], 0, "Main Gate", 311.0f, 294.0f, true, 17.5f,
             FLOOR_1F, 2, 16, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[0], true, 294.0f, 302.0f, 320.0f);
  setup_door(&w->doors[1], 1, "Street Gate", 316.0f, 393.0f, true, 17.5f,
             FLOOR_1F, 2, -1, 0.0f, false, ITEM_NONE);

  setup_door(&w->doors[2], 2, "Courtyard Wire Fence Gate", 618.0f, 262.0f,
             true, 11.5f, FLOOR_1F, 3, 4, 24.0f, false,
             ITEM_COURTYARD_KEY);
  set_door_gap(&w->doors[2], true, 262.0f, 612.0f, 624.0f);

  setup_door(&w->doors[3], 3, "Fire Escape Door", 587.0f, 250.0f, false,
             11.5f, FLOOR_1F, 4, 5, 22.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[3], false, 587.0f, 244.0f, 256.0f);

  setup_door(&w->doors[4], 4, "Watchman's Room Door", 574.0f, 234.0f, true,
             10.5f, FLOOR_1F, 5, 6, 9.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[4], true, 234.0f, 568.0f, 580.0f);

  setup_door(&w->doors[5], 5, "East Office Chained Door", 535.0f, 216.0f,
             false, 10.5f, FLOOR_1F, 5, 12, 18.0f, false,
             ITEM_CUTTING_TOOL);
  set_door_gap(&w->doors[5], false, 535.0f, 210.0f, 222.0f);

  setup_door(&w->doors[6], 6, "Bathroom Door", 538.0f, 126.0f, false, 10.5f,
             FLOOR_1F, 5, 15, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[6], false, 538.0f, 120.0f, 132.0f);

  setup_door(&w->doors[7], 7, "Press Room Door", 488.0f, 150.0f, true, 12.0f,
             FLOOR_1F, 5, 14, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[7], true, 150.0f, 482.0f, 494.0f);

  setup_door(&w->doors[8], 8, "East Office West Barred Door", 406.0f, 212.0f,
             false, 12.0f, FLOOR_1F, 5, 12, 18.0f, false, ITEM_NONE);
  w->doors[8].mark = DMARK_ONEWAY_BAR;
  set_door_gap(&w->doors[8], false, 406.0f, 206.0f, 218.0f);

  setup_door(&w->doors[9], 9, "Break Room Door", 594.0f, 72.0f, true, 10.5f,
             FLOOR_1F, 7, 8, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[9], true, 72.0f, 588.0f, 600.0f);

  setup_door(&w->doors[10], 10, "Chained Door", 311.0f, 340.0f, true, 11.5f,
             FLOOR_B1, 9, 10, 24.0f, false, ITEM_CUTTING_TOOL);
  set_door_gap(&w->doors[10], true, 340.0f, 305.0f, 317.0f);

  setup_door(&w->doors[11], 11, "B1 Locked Door", 486.0f, 104.0f, true,
             10.5f, FLOOR_B1, 11, 41, 22.0f, false, ITEM_NONE);
  w->doors[11].mark = DMARK_ONEWAY_BAR;
  set_door_gap(&w->doors[11], true, 104.0f, 480.0f, 492.0f);

  setup_door(&w->doors[12], 12, "Main Hall East Shutter", 374.0f, 258.0f,
             false, 14.0f, FLOOR_1F, 5, 16, 18.0f, false, ITEM_NONE);
  w->doors[12].mark = DMARK_SHUTTER;
  set_door_gap(&w->doors[12], false, 374.0f, 250.0f, 266.0f);

  setup_door(&w->doors[13], 13, "Reception West Door", 178.0f, 256.0f, false,
             10.5f, FLOOR_1F, 17, 18, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[13], false, 178.0f, 250.0f, 262.0f);

  setup_door(&w->doors[14], 14, "Main Hall / West Office Spade Door",
             248.0f, 160.0f, false, 11.5f, FLOOR_1F, 16, 23, 18.0f, false,
             ITEM_SPADE_KEY);
  w->doors[14].mark = DMARK_SPADE;
  set_door_gap(&w->doors[14], false, 248.0f, 154.0f, 166.0f);

  setup_door(&w->doors[15], 15, "West Office North Door", 148.0f, 152.0f,
             true, 10.5f, FLOOR_1F, 18, 23, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[15], true, 152.0f, 142.0f, 154.0f);

  setup_door(&w->doors[16], 16, "Operations Room North Door", 82.0f, 22.0f,
             true, 11.5f, FLOOR_1F, 18, 19, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[16], true, 22.0f, 76.0f, 88.0f);

  setup_door(&w->doors[17], 17, "Operations Room Chained Door", 54.0f, 98.0f,
             true, 10.5f, FLOOR_1F, 19, 20, 18.0f, false,
             ITEM_CUTTING_TOOL);
  set_door_gap(&w->doors[17], true, 98.0f, 48.0f, 60.0f);

  setup_door(&w->doors[18], 18, "Operations Room One-Way Vault Window",
             106.0f, 80.0f, false, 10.0f, FLOOR_1F, 19, 18, 18.0f, false,
             ITEM_NONE);
  w->doors[18].mark = DMARK_VAULT;
  w->doors[18].state = DOOR_UNLOCKED;
  set_door_gap(&w->doors[18], false, 106.0f, 74.0f, 86.0f);

  setup_door(&w->doors[19], 19, "Operations Back Room East Door",
             106.0f, 126.0f, false, 10.5f, FLOOR_1F, 18, 20, 18.0f, false,
             ITEM_NONE);
  w->doors[19].mark = DMARK_ONEWAY_BAR;
  set_door_gap(&w->doors[19], false, 106.0f, 120.0f, 132.0f);

  setup_door(&w->doors[20], 20, "Records Room Club Door", 46.0f, 214.0f,
             false, 10.5f, FLOOR_1F, 18, 24, 18.0f, false, ITEM_NONE);
  w->doors[20].mark = DMARK_CLUB;
  set_door_gap(&w->doors[20], false, 46.0f, 208.0f, 220.0f);

  setup_door(&w->doors[21], 21, "Records Room Heart Door", 92.0f, 148.0f,
             true, 10.5f, FLOOR_1F, 20, 24, 18.0f, false, ITEM_HEART_KEY);
  w->doors[21].mark = DMARK_HEART;
  set_door_gap(&w->doors[21], true, 148.0f, 86.0f, 98.0f);

  setup_door(&w->doors[22], 22, "Safety Deposit Room Door", 160.0f, 116.0f,
             true, 10.5f, FLOOR_1F, 18, 21, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[22], true, 116.0f, 154.0f, 166.0f);

  setup_door(&w->doors[23], 23, "Darkroom Door", 228.0f, 38.0f, true, 10.5f,
             FLOOR_1F, 18, 22, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[23], true, 38.0f, 222.0f, 234.0f);

  setup_door(&w->doors[24], 24, "2F Fire Escape Door", 587.0f, 250.0f, false,
             10.5f, FLOOR_2F, 28, 29, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[24], false, 587.0f, 244.0f, 256.0f);

  setup_door(&w->doors[25], 25, "Art Room Door", 496.0f, 166.0f, false, 10.5f,
             FLOOR_2F, 29, 30, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[25], false, 496.0f, 160.0f, 172.0f);

  setup_door(&w->doors[26], 26, "Waiting Room East Spade Door", 474.0f, 210.0f,
             false, 11.5f, FLOOR_2F, 31, 29, 18.0f, false,
             ITEM_SPADE_KEY);
  w->doors[26].mark = DMARK_SPADE;
  set_door_gap(&w->doors[26], false, 474.0f, 204.0f, 216.0f);

  setup_door(&w->doors[27], 27, "Waiting Room West Door", 392.0f, 228.0f,
             false, 10.5f, FLOOR_2F, 32, 31, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[27], false, 392.0f, 222.0f, 234.0f);

  setup_door(&w->doors[28], 28, "2F Main Hall West Spade Door", 240.0f,
             166.0f, false, 11.5f, FLOOR_2F, 32, 47, 18.0f, false,
             ITEM_SPADE_KEY);
  w->doors[28].mark = DMARK_SPADE;
  set_door_gap(&w->doors[28], false, 240.0f, 160.0f, 172.0f);

  setup_door(&w->doors[29], 29, "2F Shower Room Door", 146.0f, 42.0f, true,
             10.5f, FLOOR_2F, 34, 33, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[29], true, 42.0f, 140.0f, 152.0f);

  setup_door(&w->doors[30], 30, "3F West Corridor Door", 120.0f, 12.0f,
             false, 10.5f, FLOOR_3F, 35, 36, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[30], false, 120.0f, 6.0f, 18.0f);

  setup_door(&w->doors[31], 31, "3F West Storage Room Door", 46.0f, 58.0f,
             false, 10.5f, FLOOR_3F, 36, 58, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[31], false, 46.0f, 52.0f, 64.0f);

  /* New doors 32..68 */
  setup_door(&w->doors[32], 32, "1F East North Shutter", 524.0f, 86.0f, true,
             12.0f, FLOOR_1F, 5, 37, 18.0f, false, ITEM_NONE);
  w->doors[32].mark = DMARK_ONEWAY_BAR;
  set_door_gap(&w->doors[32], true, 86.0f, 518.0f, 530.0f);

  setup_door(&w->doors[33], 33, "Interrogation Room Heart Door", 422.0f,
             52.0f, false, 12.0f, FLOOR_1F, 37, 26, 18.0f, false,
             ITEM_HEART_KEY);
  w->doors[33].mark = DMARK_HEART;
  set_door_gap(&w->doors[33], false, 422.0f, 46.0f, 58.0f);

  setup_door(&w->doors[34], 34, "Observation Room Club Door", 422.0f, 88.0f,
             false, 12.0f, FLOOR_1F, 37, 25, 18.0f, false, ITEM_NONE);
  w->doors[34].mark = DMARK_CLUB;
  set_door_gap(&w->doors[34], false, 422.0f, 82.0f, 94.0f);

  setup_door(&w->doors[35], 35, "Boiler Courtyard Door", 524.0f, 28.0f, true,
             12.0f, FLOOR_1F, 37, 38, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[35], true, 28.0f, 518.0f, 530.0f);

  setup_door(&w->doors[36], 36, "Boiler Room Door", 482.0f, -14.0f, false,
             12.0f, FLOOR_1F, 38, 27, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[36], false, 482.0f, -20.0f, -8.0f);

  setup_door(&w->doors[37], 37, "Parking Garage Exit Gate", 280.0f, 112.0f,
             true, 64.0f, FLOOR_B1, 39, 39, 18.0f, false, ITEM_NONE);
  w->doors[37].mark = DMARK_HAZARD;
  set_door_gap(&w->doors[37], true, 112.0f, 248.0f, 312.0f);

  setup_door(&w->doors[38], 38, "Elevator Controls Room Door", 334.0f,
             112.0f, true, 12.0f, FLOOR_B1, 39, 40, 18.0f, false,
             ITEM_DIAMOND_KEY);
  w->doors[38].mark = DMARK_DIAMOND;
  set_door_gap(&w->doors[38], true, 112.0f, 328.0f, 340.0f);

  setup_door(&w->doors[39], 39, "Parking Garage East Door", 354.0f, 144.0f,
             false, 12.0f, FLOOR_B1, 39, 41, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[39], false, 354.0f, 138.0f, 150.0f);

  setup_door(&w->doors[40], 40, "Firing Range Door", 460.0f, 132.0f, true,
             12.0f, FLOOR_B1, 41, 42, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[40], true, 132.0f, 454.0f, 466.0f);

  setup_door(&w->doors[41], 41, "Firing Range Diamond Door", 428.0f, 52.0f,
             true, 12.0f, FLOOR_B1, 42, 43, 18.0f, false, ITEM_DIAMOND_KEY);
  w->doors[41].mark = DMARK_DIAMOND;
  set_door_gap(&w->doors[41], true, 52.0f, 422.0f, 434.0f);

  setup_door(&w->doors[42], 42, "Kennel West Door", 450.0f, 272.0f, true,
             12.0f, FLOOR_B1, 41, 44, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[42], true, 272.0f, 444.0f, 456.0f);

  setup_door(&w->doors[43], 43, "Kennel East Door", 490.0f, 272.0f, true,
             12.0f, FLOOR_B1, 41, 44, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[43], true, 272.0f, 484.0f, 496.0f);

  setup_door(&w->doors[44], 44, "Morgue Door", 544.0f, 258.0f, false,
             12.0f, FLOOR_B1, 41, 45, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[44], false, 544.0f, 252.0f, 264.0f);

  setup_door(&w->doors[45], 45, "Generator Room Door", 544.0f, 142.0f,
             false, 12.0f, FLOOR_B1, 41, 46, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[45], false, 544.0f, 136.0f, 148.0f);

  setup_door(&w->doors[46], 46, "Workers' Storage Door", 390.0f, 92.0f,
             false, 10.5f, FLOOR_UG_LOWER, 70, 70, 18.0f, true,
             ITEM_NONE);
  set_door_gap(&w->doors[46], false, 390.0f, 86.0f, 98.0f);

  setup_door(&w->doors[47], 47, "Library / Lounge Door", 154.0f, 204.0f,
             true, 12.0f, FLOOR_2F, 47, 48, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[47], true, 204.0f, 148.0f, 160.0f);

  setup_door(&w->doors[48], 48, "Lounge West Door", 124.0f, 256.0f, false,
             12.0f, FLOOR_2F, 48, 49, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[48], false, 124.0f, 250.0f, 262.0f);

  setup_door(&w->doors[49], 49, "Shower Room West Door", 36.0f, 42.0f,
             true, 12.0f, FLOOR_2F, 34, 49, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[49], true, 42.0f, 30.0f, 42.0f);

  setup_door(&w->doors[50], 50, "S.T.A.R.S. Office Door", 46.0f, 152.0f,
             false, 12.0f, FLOOR_2F, 49, 50, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[50], false, 46.0f, 146.0f, 158.0f);

  setup_door(&w->doors[51], 51, "Armory Door", 100.0f, 92.0f, true, 12.0f,
             FLOOR_2F, 50, 51, 18.0f, false, ITEM_NONE);
  set_door_gap(&w->doors[51], true, 92.0f, 94.0f, 106.0f);

  setup_door(&w->doors[52], 52, "Linen Room Diamond Door", 86.0f, 248.0f,
             true, 12.0f, FLOOR_2F, 49, 52, 18.0f, false, ITEM_DIAMOND_KEY);
  w->doors[52].mark = DMARK_DIAMOND;
  set_door_gap(&w->doors[52], true, 248.0f, 80.0f, 92.0f);

  setup_door(&w->doors[53], 53, "Chief's Office West Door", 414.0f, 76.0f,
             false, 0.0f, FLOOR_2F, 53, 54, 18.0f, true, ITEM_NONE);
  w->doors[53].state = DOOR_UNLOCKED;
  w->doors[53].passable = true;
  set_door_gap(&w->doors[53], false, 414.0f, 68.0f, 84.0f);

  setup_door(&w->doors[54], 54, "Chief's Office South Door", 490.0f, 96.0f,
             true, 12.0f, FLOOR_2F, 54, 53, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[54], true, 96.0f, 484.0f, 496.0f);

  setup_door(&w->doors[55], 55, "Private Collection Room Door", 408.0f,
             136.0f, true, 12.0f, FLOOR_2F, 53, 55, 18.0f, true,
             ITEM_NONE);
  set_door_gap(&w->doors[55], true, 136.0f, 402.0f, 414.0f);

  setup_door(&w->doors[56], 56, "Electronically-locked Door", 446.0f,
             136.0f, true, 12.0f, FLOOR_2F, 55, 56, 18.0f, false,
             ITEM_NONE);
  w->doors[56].mark = DMARK_ELEC;
  set_door_gap(&w->doors[56], true, 136.0f, 440.0f, 452.0f);

  setup_door(&w->doors[57], 57, "Chief's Office East Door", 506.0f, 40.0f,
             false, 12.0f, FLOOR_2F, 54, 57, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[57], false, 506.0f, 34.0f, 46.0f);

  setup_door(&w->doors[58], 58, "Helicopter Fire Barrier", 524.0f, 128.0f,
             true, 28.0f, FLOOR_2F, 29, 57, 18.0f, false, ITEM_NONE);
  w->doors[58].mark = DMARK_HAZARD;
  set_door_gap(&w->doors[58], true, 128.0f, 510.0f, 538.0f);

  setup_door(&w->doors[59], 59, "Roof / East Hallway Door", 612.0f, 144.0f,
             false, 12.0f, FLOOR_2F, 57, 29, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[59], false, 612.0f, 138.0f, 150.0f);

  setup_door(&w->doors[60], 60, "West Storage C4 Barricade", 86.0f, 166.0f,
             true, 20.0f, FLOOR_3F, 58, 58, 18.0f, false, ITEM_NONE);
  w->doors[60].mark = DMARK_HAZARD;
  set_door_gap(&w->doors[60], true, 166.0f, 76.0f, 96.0f);

  setup_door(&w->doors[61], 61, "3F West Storage / Library Door",
             124.0f, 134.0f, false, 12.0f, FLOOR_3F, 58, 59, 18.0f, true,
             ITEM_NONE);
  set_door_gap(&w->doors[61], false, 124.0f, 128.0f, 140.0f);

  setup_door(&w->doors[62], 62, "3F Library / Main Hall Bridge",
             240.0f, 92.0f, false, 12.0f, FLOOR_3F, 59, 61, 18.0f, false,
             ITEM_NONE);
  set_door_gap(&w->doors[62], false, 240.0f, 86.0f, 98.0f);

  setup_door(&w->doors[63], 63, "3F Clock Tower Door", 240.0f, 260.0f,
             false, 12.0f, FLOOR_3F, 61, 60, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[63], false, 240.0f, 254.0f, 266.0f);

  setup_door(&w->doors[64], 64, "3F East Storage / Main Hall Door",
             392.0f, 58.0f, false, 12.0f, FLOOR_3F, 62, 61, 18.0f, false,
             ITEM_NONE);
  w->doors[64].mark = DMARK_ONEWAY_BAR;
  set_door_gap(&w->doors[64], false, 392.0f, 52.0f, 64.0f);

  setup_door(&w->doors[65], 65, "3F East Storage Heart Door", 472.0f,
             136.0f, true, 12.0f, FLOOR_3F, 62, 63, 18.0f, false,
             ITEM_HEART_KEY);
  w->doors[65].mark = DMARK_HEART;
  set_door_gap(&w->doors[65], true, 136.0f, 466.0f, 478.0f);

  setup_door(&w->doors[66], 66, "3F East Storage / Balcony Door", 496.0f,
             62.0f, false, 12.0f, FLOOR_3F, 62, 64, 18.0f, true,
             ITEM_NONE);
  set_door_gap(&w->doors[66], false, 496.0f, 56.0f, 68.0f);

  setup_door(&w->doors[67], 67, "Machinery Room Door", 284.0f, 134.0f,
             false, 0.0f, FLOOR_UG_MIDDLE, 66, 67, 18.0f, true,
             ITEM_NONE);
  w->doors[67].state = DOOR_UNLOCKED;
  w->doors[67].passable = true;
  set_door_gap(&w->doors[67], false, 284.0f, 128.0f, 140.0f);

  setup_door(&w->doors[68], 68, "Operator's Room Door", 230.0f, 248.0f,
             true, 12.0f, FLOOR_UG_MIDDLE, 67, 69, 18.0f, true,
             ITEM_NONE);
  set_door_gap(&w->doors[68], true, 248.0f, 224.0f, 236.0f);

  setup_door(&w->doors[69], 69, "Boiler Room Interior Door", 436.0f, -34.0f,
             true, 10.5f, FLOOR_1F, 27, 27, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[69], true, -34.0f, 430.0f, 442.0f);

  setup_door(&w->doors[70], 70, "3F Balcony Door", 508.0f, 104.0f,
             true, 11.5f, FLOOR_3F, 64, 64, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[70], true, 104.0f, 502.0f, 514.0f);

  setup_door(&w->doors[71], 71, "Elevator Controls Inner Door", 304.0f, 32.0f,
             true, 11.5f, FLOOR_B1, 40, 40, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[71], true, 32.0f, 298.0f, 310.0f);

  setup_door(&w->doors[72], 72, "Firing Range Target Area Door", 406.0f, 62.0f,
             false, 10.5f, FLOOR_B1, 42, 42, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[72], false, 406.0f, 56.0f, 68.0f);

  setup_door(&w->doors[73], 73, "Steam Barrier", 86.0f, 22.0f,
             false, 16.0f, FLOOR_2F, 34, 34, 18.0f, false, ITEM_NONE);
  w->doors[73].mark = DMARK_HAZARD;
  set_door_gap(&w->doors[73], false, 86.0f, 14.0f, 30.0f);

  setup_door(&w->doors[74], 74, "3F Clock Tower West Door", 124.0f, 256.0f,
             false, 11.5f, FLOOR_3F, 36, 60, 18.0f, true, ITEM_NONE);
  set_door_gap(&w->doors[74], false, 124.0f, 250.0f, 262.0f);

  /* World items (Claire 2nd Run, Hardcore) */
  static const struct {
    ItemId item;
    int count;
    float x, y;
    FloorId floor;
    int room;
  } item_tbl[WORLD_ITEM_COUNT] = {
    /* 1F */
    { ITEM_INK_RIBBON, 1, 132.0f, 308.0f, FLOOR_1F, 0 },
    { ITEM_RED_HERB, 1, 432.0f, 326.0f, FLOOR_1F, 3 },
    { ITEM_BLUE_HERB, 1, 494.0f, 354.0f, FLOOR_1F, 3 },
    { ITEM_CUTTING_TOOL, 1, 594.0f, 268.0f, FLOOR_1F, 3 },
    { ITEM_LC_AMMO, 6, 608.0f, 248.0f, FLOOR_1F, 4 },
    { ITEM_WOODEN_BOARDS, 1, 632.0f, 204.0f, FLOOR_1F, 4 },
    { ITEM_COMBAT_KNIFE, 1, 635.0f, 134.0f, FLOOR_1F, 7 },
    { ITEM_FLAME_ROUNDS, 2, 604.0f, 44.0f, FLOOR_1F, 7 },
    { ITEM_BLUE_HERB, 1, 602.0f, 86.0f, FLOOR_1F, 8 },
    { ITEM_HG_GUNPOWDER_W, 1, 587.5f, 122.0f, FLOOR_1F, 8 },
    { ITEM_LC_AMMO, 8, 598.5f, 122.0f, FLOOR_1F, 8 },
    { ITEM_ELECTRICAL_PART, 1, 596.0f, 123.0f, FLOOR_1F, 8 },
    { ITEM_SMG_AMMO, 50, 616.0f, 128.0f, FLOOR_1F, 8 },
    /* B1 Guardroom */
    { ITEM_COURTYARD_KEY, 1, 298.0f, 348.0f, FLOOR_B1, 10 },
    { ITEM_LC_AMMO, 10, 306.0f, 348.0f, FLOOR_B1, 10 },
    { ITEM_HAND_GRENADE, 1, 324.0f, 348.0f, FLOOR_B1, 10 },
    { ITEM_QUICKDRAW, 6, 324.0f, 358.0f, FLOOR_B1, 10 },
    /* 1F East & Main & West */
    { ITEM_INK_RIBBON, 2, 524.0f, 244.0f, FLOOR_1F, 12 },
    { ITEM_FLASH_GRENADE, 1, 506.0f, 224.0f, FLOOR_1F, 12 },
    { ITEM_LC_AMMO, 5, 492.0f, 246.0f, FLOOR_1F, 12 },
    { ITEM_GUNPOWDER, 1, 476.0f, 184.0f, FLOOR_1F, 12 },
    { ITEM_VALVE_HANDLE, 1, 438.0f, 240.0f, FLOOR_1F, 12 },
    { ITEM_HG_GUNPOWDER_W, 1, 418.0f, 244.0f, FLOOR_1F, 12 },
    { ITEM_WOODEN_BOARDS, 1, 432.0f, 120.0f, FLOOR_1F, 13 },
    { ITEM_LC_AMMO, 5, 442.0f, 138.0f, FLOOR_1F, 13 },
    { ITEM_LC_AMMO, 5, 482.0f, 118.0f, FLOOR_1F, 14 },
    { ITEM_FIRST_AID, 1, 562.0f, 118.0f, FLOOR_1F, 15 },
    { ITEM_FIRST_AID, 1, 356.0f, 264.0f, FLOOR_1F, 16 },
    { ITEM_INK_RIBBON, 2, 311.0f, 194.0f, FLOOR_1F, 16 },
    { ITEM_GREEN_HERB, 1, 230.0f, 224.0f, FLOOR_1F, 17 },
    { ITEM_LC_AMMO, 6, 196.0f, 240.0f, FLOOR_1F, 17 },
    { ITEM_GREEN_HERB, 1, 214.0f, 30.0f, FLOOR_1F, 18 },
    { ITEM_WOODEN_BOARDS, 1, 234.0f, 32.0f, FLOOR_1F, 18 },
    { ITEM_LC_AMMO, 3, 120.0f, 18.0f, FLOOR_1F, 18 },
    { ITEM_MAP_1F, 1, 62.0f, 36.0f, FLOOR_1F, 19 },
    { ITEM_LC_AMMO, 4, 92.0f, 42.0f, FLOOR_1F, 19 },
    { ITEM_GREEN_HERB, 1, 78.0f, 108.0f, FLOOR_1F, 20 },
    { ITEM_FLASH_GRENADE, 1, 96.0f, 108.0f, FLOOR_1F, 20 },
    { ITEM_WOODEN_BOARDS, 1, 74.0f, 140.0f, FLOOR_1F, 20 },
    { ITEM_ELECTRONIC_GADGET, 1, 58.0f, 120.0f, FLOOR_1F, 20 },
    { ITEM_LC_AMMO, 5, 144.0f, 65.0f, FLOOR_1F, 21 },
    { ITEM_GUNPOWDER, 1, 144.0f, 46.0f, FLOOR_1F, 21 },
    { ITEM_COMBAT_KNIFE, 1, 144.0f, 84.0f, FLOOR_1F, 21 },
    { ITEM_HIP_POUCH, 1, 166.0f, 46.0f, FLOOR_1F, 21 },
    { ITEM_FLAME_ROUNDS, 2, 166.0f, 84.0f, FLOOR_1F, 21 },
    { ITEM_GUNPOWDER, 1, 215.0f, 49.5f, FLOOR_1F, 22 },
    { ITEM_INK_RIBBON, 3, 215.0f, 71.5f, FLOOR_1F, 22 },
    { ITEM_RED_HERB, 1, 224.0f, 104.0f, FLOOR_1F, 22 },
    { ITEM_LC_AMMO, 2, 147.0f, 196.0f, FLOOR_1F, 23 },
    { ITEM_GUNPOWDER, 1, 146.0f, 164.0f, FLOOR_1F, 23 },
    { ITEM_JACK_HANDLE, 1, 90.0f, 162.0f, FLOOR_1F, 24 },
    { ITEM_HAND_GRENADE, 1, 78.0f, 162.0f, FLOOR_1F, 24 },
    { ITEM_INK_RIBBON, 2, 58.0f, 232.0f, FLOOR_1F, 24 },
    { ITEM_GUNPOWDER, 1, 408.0f, 92.0f, FLOOR_1F, 25 },
    { ITEM_LC_AMMO, 7, 408.0f, 62.0f, FLOOR_1F, 26 },
    { ITEM_INK_RIBBON, 2, 382.0f, 46.0f, FLOOR_1F, 26 },
    { ITEM_PORTABLE_SAFE, 1, 382.0f, 64.0f, FLOOR_1F, 26 },
    { ITEM_HG_GUNPOWDER_W, 1, 435.0f, 78.0f, FLOOR_1F, 37 },
    { ITEM_GREEN_HERB, 1, 598.0f, -4.0f, FLOOR_1F, 38 },
    { ITEM_GREEN_HERB, 1, 614.0f, -4.0f, FLOOR_1F, 38 },
    /* 2F */
    { ITEM_GREEN_HERB, 1, 576.0f, 252.0f, FLOOR_2F, 29 },
    { ITEM_WOODEN_BOARDS, 1, 484.0f, 140.0f, FLOOR_2F, 29 },
    { ITEM_RED_HERB, 1, 514.0f, 140.0f, FLOOR_2F, 29 },
    { ITEM_KEY_CARD, 1, 544.0f, 168.0f, FLOOR_2F, 30 },
    { ITEM_STATUE_ARM, 1, 518.0f, 222.0f, FLOOR_2F, 30 },
    { ITEM_GREEN_HERB, 1, 432.0f, 214.0f, FLOOR_2F, 31 },
    { ITEM_LC_AMMO, 3, 248.0f, 252.0f, FLOOR_2F, 32 },
    { ITEM_LC_AMMO, 3, 214.0f, 52.0f, FLOOR_2F, 33 },
    { ITEM_RED_HERB, 1, 110.0f, 52.0f, FLOOR_2F, 33 },
    { ITEM_BEJEWELED_BOX, 1, 156.0f, 32.0f, FLOOR_2F, 34 },
    { ITEM_FLAME_ROUNDS, 2, 154.0f, 13.0f, FLOOR_2F, 34 },
    { ITEM_GUNPOWDER, 1, 112.0f, 29.0f, FLOOR_2F, 34 },
    /* 3F West Stairwell & Corridor */
    { ITEM_LC_AMMO, 4, 186.0f, 52.0f, FLOOR_3F, 35 },
    { ITEM_SPADE_KEY, 1, 140.0f, 18.0f, FLOOR_3F, 35 },
    { ITEM_GUNPOWDER_LARGE, 1, 35.0f, 174.0f, FLOOR_3F, 36 },
    /* 2F West & Chief's Wing & Roof */
    { ITEM_RED_BOOK, 1, 222.0f, 148.0f, FLOOR_2F, 47 },
    { ITEM_LC_AMMO, 6, 148.0f, 76.0f, FLOOR_2F, 47 },
    { ITEM_COMBAT_KNIFE, 1, 142.0f, 190.0f, FLOOR_2F, 47 },
    { ITEM_MAP_UPPER, 1, 148.0f, 252.0f, FLOOR_2F, 48 },
    { ITEM_FLAME_ROUNDS, 2, 80.0f, 52.0f, FLOOR_2F, 49 },
    { ITEM_BATTERY, 1, 62.0f, 108.0f, FLOOR_2F, 50 },
    { ITEM_FIRST_AID, 1, 111.0f, 168.0f, FLOOR_2F, 50 },
    { ITEM_RED_HERB, 1, 62.0f, 156.0f, FLOOR_2F, 50 },
    { ITEM_HG_GUNPOWDER_W, 1, 112.0f, 194.0f, FLOOR_2F, 50 },
    { ITEM_FLASH_GRENADE, 1, 112.0f, 144.0f, FLOOR_2F, 50 },
    { ITEM_FLAME_ROUNDS, 2, 112.0f, 122.0f, FLOOR_2F, 50 },
    { ITEM_LC_AMMO, 6, 100.0f, 112.0f, FLOOR_2F, 50 },
    { ITEM_MQ11, 24, 99.0f, 77.0f, FLOOR_2F, 51 },
    { ITEM_GUNPOWDER, 1, 100.0f, 234.0f, FLOOR_2F, 52 },
    { ITEM_PORTABLE_SAFE, 1, 68.0f, 232.0f, FLOOR_2F, 52 },
    { ITEM_SMG_AMMO, 50, 466.0f, 62.0f, FLOOR_2F, 54 },
    { ITEM_LOVERS_RELIEF, 1, 410.0f, 174.0f, FLOOR_2F, 55 },
    { ITEM_INK_RIBBON, 1, 458.0f, 160.0f, FLOOR_2F, 55 },
    { ITEM_GARAGE_CARD, 1, 446.0f, 127.0f, FLOOR_2F, 56 },
    { ITEM_GREEN_HERB, 1, 612.0f, 108.0f, FLOOR_2F, 57 },
    { ITEM_LC_AMMO, 4, 596.0f, 166.0f, FLOOR_2F, 57 },
    /* 3F Storage, Main Hall, East Wing */
    { ITEM_GUNPOWDER, 1, 58.0f, 76.0f, FLOOR_3F, 58 },
    { ITEM_WOODEN_BOARDS, 1, 86.0f, 76.0f, FLOOR_3F, 58 },
    { ITEM_LC_AMMO, 4, 58.0f, 114.0f, FLOOR_3F, 58 },
    { ITEM_GREEN_HERB, 1, 249.0f, 260.0f, FLOOR_3F, 61 },
    { ITEM_LARGE_GEAR, 1, 444.0f, 114.0f, FLOOR_3F, 62 },
    { ITEM_BLUE_HERB, 1, 446.0f, 72.0f, FLOOR_3F, 62 },
    { ITEM_FLAME_ROUNDS, 2, 482.0f, 124.0f, FLOOR_3F, 62 },
    { ITEM_BOXED_ELEC_PART, 1, 460.0f, 170.0f, FLOOR_3F, 63 },
    { ITEM_COMBAT_KNIFE, 1, 484.0f, 158.0f, FLOOR_3F, 63 },
    { ITEM_WOODEN_BOARDS, 1, 516.0f, 36.0f, FLOOR_3F, 64 },
    { ITEM_LC_AMMO, 4, 510.0f, 62.0f, FLOOR_3F, 64 },
    { ITEM_FLASH_GRENADE, 1, 540.0f, 88.0f, FLOOR_3F, 64 },
    { ITEM_BLUE_HERB, 1, 544.0f, 154.0f, FLOOR_3F, 64 },
    /* B1 Police Station */
    { ITEM_JMB_HP3, 13, 324.0f, 262.0f, FLOOR_B1, 39 },
    { ITEM_MAP_B1, 1, 284.0f, 20.0f, FLOOR_B1, 40 },
    { ITEM_BLUE_HERB, 1, 344.0f, 96.0f, FLOOR_B1, 40 },
    { ITEM_HG_GUNPOWDER_W, 1, 326.0f, 82.0f, FLOOR_B1, 40 },
    { ITEM_SHOULDER_STOCK, 1, 326.0f, 92.0f, FLOOR_B1, 40 },
    { ITEM_BLUE_HERB, 1, 392.0f, 280.0f, FLOOR_B1, 41 },
    { ITEM_FLAME_ROUNDS, 2, 422.0f, 118.0f, FLOOR_B1, 42 },
    { ITEM_TIN_BOX, 1, 458.0f, 108.0f, FLOOR_B1, 42 },
    { ITEM_RED_HERB, 1, 446.0f, 39.0f, FLOOR_B1, 43 },
    { ITEM_HG_GUNPOWDER_W, 1, 418.0f, 260.0f, FLOOR_B1, 44 },
    { ITEM_DIAMOND_KEY, 1, 558.0f, 230.0f, FLOOR_B1, 45 },
    { ITEM_FLASH_GRENADE, 1, 558.0f, 276.0f, FLOOR_B1, 45 },
    { ITEM_RED_HERB, 1, 586.0f, 276.0f, FLOOR_B1, 45 },
    /* Underground Facility */
    { ITEM_INK_RIBBON, 1, 306.0f, 78.0f, FLOOR_UG_UPPER, 65 },
    { ITEM_FLAME_ROUNDS, 2, 294.0f, 74.0f, FLOOR_UG_UPPER, 65 },
    { ITEM_HAND_GRENADE, 1, 348.0f, 110.0f, FLOOR_UG_LOWER, 70 },
    { ITEM_GUNPOWDER, 1, 152.0f, 130.0f, FLOOR_UG_MIDDLE, 67 },
    { ITEM_GREEN_HERB, 1, 149.0f, 148.0f, FLOOR_UG_MIDDLE, 67 },
    { ITEM_GREEN_HERB, 1, 276.0f, 162.0f, FLOOR_UG_LOWER, 68 },
    { ITEM_LC_AMMO, 8, 262.0f, 162.0f, FLOOR_UG_LOWER, 68 },
    { ITEM_LC_AMMO, 7, 146.0f, 164.0f, FLOOR_UG_LOWER, 68 },
    { ITEM_RED_HERB, 1, 146.0f, 140.0f, FLOOR_UG_LOWER, 68 },
    { ITEM_LC_AMMO, 7, 164.0f, 68.0f, FLOOR_UG_LOWER, 68 },
    { ITEM_HAND_GRENADE, 1, 182.0f, 78.0f, FLOOR_UG_LOWER, 68 },
    { ITEM_GREEN_HERB, 1, 206.0f, 118.0f, FLOOR_UG_LOWER, 68 },
    { ITEM_INK_RIBBON, 1, 226.0f, 260.0f, FLOOR_UG_MIDDLE, 69 },
    { ITEM_SUPPRESSOR_MQ11, 1, 404.0f, 80.0f, FLOOR_UG_LOWER, 70 },
    { ITEM_HP_ROUNDS, 5, 406.0f, 102.0f, FLOOR_UG_LOWER, 70 },
  };
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    w->items[i] = (WorldItem){ i, item_tbl[i].item, item_tbl[i].count,
                               item_tbl[i].x, item_tbl[i].y,
                               item_tbl[i].floor, item_tbl[i].room, -1,
                               false };
  }
  static const struct {
    int container;
    int room;
    ItemId item;
  } container_item_map[CONTAINER_COUNT] = {
    { 0, 8, ITEM_HG_GUNPOWDER_W },
    { 1, 8, ITEM_LC_AMMO },
    { 2, 22, ITEM_GUNPOWDER },
    { 3, 22, ITEM_INK_RIBBON },
    { 4, 37, ITEM_HG_GUNPOWDER_W },
    { 5, 21, ITEM_GUNPOWDER },
    { 6, 21, ITEM_LC_AMMO },
    { 7, 21, ITEM_COMBAT_KNIFE },
    { 8, 21, ITEM_HIP_POUCH },
    { 9, 21, ITEM_FLAME_ROUNDS },
    { 10, 23, ITEM_LC_AMMO },
    { 11, 34, ITEM_FLAME_ROUNDS },
    { 12, 34, ITEM_GUNPOWDER },
    { 13, 50, ITEM_FIRST_AID },
    { 14, 51, ITEM_MQ11 },
    { 15, 64, ITEM_LC_AMMO },
    { 16, 64, ITEM_FLASH_GRENADE },
    { 17, 40, ITEM_SHOULDER_STOCK },
    { 18, 44, ITEM_HG_GUNPOWDER_W },
    { 19, 45, ITEM_DIAMOND_KEY },
    { 20, 45, ITEM_FLASH_GRENADE },
    { 21, 45, ITEM_RED_HERB },
    { 22, 39, ITEM_JMB_HP3 },
    { 23, 70, ITEM_SUPPRESSOR_MQ11 },
    { 24, 67, ITEM_GUNPOWDER },
    { 25, 69, ITEM_INK_RIBBON },
  };
  for (int k = 0; k < CONTAINER_COUNT; k++) {
    for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
      if (w->items[i].container_id < 0 &&
          w->items[i].room_id == container_item_map[k].room &&
          w->items[i].item == container_item_map[k].item) {
        w->items[i].container_id = k;
        break;
      }
    }
  }

  static const Container container_tbl[CONTAINER_COUNT] = {
    { 0, CONT_LOCKER, "Locker", 584.0f, 110.0f, 591.0f, 117.0f,
      FLOOR_1F, 8, ITEM_NONE, false },
    { 1, CONT_LOCKER, "Locker", 595.0f, 110.0f, 602.0f, 117.0f,
      FLOOR_1F, 8, ITEM_NONE, false },
    { 2, CONT_LOCKER, "Locker", 199.0f, 46.0f, 205.0f, 53.0f,
      FLOOR_1F, 22, ITEM_NONE, false },
    { 3, CONT_LOCKER, "Locker", 199.0f, 68.0f, 205.0f, 75.0f,
      FLOOR_1F, 22, ITEM_NONE, false },
    { 4, CONT_LOCKER, "Locker", 423.0f, 74.0f, 430.0f, 82.0f,
      FLOOR_1F, 37, ITEM_NONE, false },
    { 5, CONT_LOCKER, "Locker 102", 133.0f, 42.0f, 139.0f, 49.0f,
      FLOOR_1F, 21, ITEM_SPARE_KEY, false },
    { 6, CONT_LOCKER, "Locker 109", 133.0f, 61.0f, 139.0f, 68.0f,
      FLOOR_1F, 21, ITEM_NONE, false },
    { 7, CONT_LOCKER, "Locker 103", 133.0f, 80.0f, 139.0f, 87.0f,
      FLOOR_1F, 21, ITEM_SPARE_KEY, false },
    { 8, CONT_LOCKER, "Locker 203", 171.0f, 42.0f, 177.0f, 49.0f,
      FLOOR_1F, 21, ITEM_SPARE_KEY, false },
    { 9, CONT_LOCKER, "Locker 208", 171.0f, 80.0f, 177.0f, 87.0f,
      FLOOR_1F, 21, ITEM_SPARE_KEY, false },
    { 10, CONT_LOCKER, "Locker", 135.0f, 192.0f, 141.0f, 200.0f,
      FLOOR_1F, 23, ITEM_NONE, false },
    { 11, CONT_LOCKER, "Locker", 160.0f, 7.0f, 167.0f, 15.0f,
      FLOOR_2F, 34, ITEM_NONE, false },
    { 12, CONT_LOCKER, "Locker", 108.0f, 34.0f, 115.0f, 41.0f,
      FLOOR_2F, 34, ITEM_NONE, false },
    { 13, CONT_BAG, "First Aid Bag", 117.0f, 164.0f, 123.0f, 172.0f,
      FLOOR_2F, 50, ITEM_NONE, false },
    { 14, CONT_LOCKER, "Weapons Locker", 94.0f, 63.0f, 104.0f, 71.0f,
      FLOOR_2F, 51, ITEM_NONE, false },
    { 15, CONT_LOCKER, "Locker", 497.0f, 58.0f, 503.0f, 66.0f,
      FLOOR_3F, 64, ITEM_NONE, false },
    { 16, CONT_LOCKER, "Locker", 536.0f, 96.0f, 544.0f, 102.0f,
      FLOOR_3F, 64, ITEM_NONE, false },
    { 17, CONT_LOCKER, "Locker", 322.0f, 98.0f, 330.0f, 104.0f,
      FLOOR_B1, 40, ITEM_NONE, false },
    { 18, CONT_BASKET, "Basket Stack", 405.0f, 256.0f, 412.0f, 264.0f,
      FLOOR_B1, 44, ITEM_NONE, false },
    { 19, CONT_BODY_LOCKER, "Body Locker", 554.0f, 217.0f, 562.0f, 224.0f,
      FLOOR_B1, 45, ITEM_NONE, false },
    { 20, CONT_BODY_LOCKER, "Body Locker", 554.0f, 282.0f, 562.0f, 289.0f,
      FLOOR_B1, 45, ITEM_NONE, false },
    { 21, CONT_BODY_LOCKER, "Body Locker", 582.0f, 282.0f, 590.0f, 289.0f,
      FLOOR_B1, 45, ITEM_NONE, false },
    { 22, CONT_TRUNK, "Police Car Trunk", 330.0f, 256.0f, 346.0f, 268.0f,
      FLOOR_B1, 39, ITEM_CAR_KEY, false },
    { 23, CONT_CABINET, "Locked Cabinet", 411.0f, 76.0f, 417.0f, 84.0f,
      FLOOR_UG_LOWER, 70, ITEM_USB_DONGLE, false },
    { 24, CONT_LOCKER, "Locker", 141.0f, 126.0f, 146.0f, 134.0f,
      FLOOR_UG_MIDDLE, 67, ITEM_NONE, false },
    { 25, CONT_LOCKER, "Locker", 215.0f, 256.0f, 220.0f, 264.0f,
      FLOOR_UG_MIDDLE, 69, ITEM_NONE, false },
  };
  memcpy(w->containers, container_tbl, sizeof(container_tbl));

  /* Facilities */
  w->facilities[0] = (Facility){ FAC_ITEMBOX, 616.0f, 84.0f, FLOOR_1F, 8 };
  w->facilities[1] = (Facility){ FAC_TYPEWRITER, 604.0f, 92.0f, FLOOR_1F, 8 };
  w->facilities[2] = (Facility){ FAC_ITEMBOX, 312.0f, 358.0f, FLOOR_B1, 10 };
  w->facilities[3] = (Facility){ FAC_TYPEWRITER, 216.0f, 62.0f, FLOOR_1F, 22 };
  w->facilities[4] = (Facility){ FAC_ITEMBOX, 228.0f, 96.0f, FLOOR_1F, 22 };
  w->facilities[5] = (Facility){ FAC_TYPEWRITER, 304.0f, 60.0f,
                                 FLOOR_UG_UPPER, 65 };
  w->facilities[6] = (Facility){ FAC_ITEMBOX, 320.0f, 60.0f,
                                 FLOOR_UG_UPPER, 65 };
  w->facilities[7] = (Facility){ FAC_TYPEWRITER, 224.0f, 272.0f,
                                 FLOOR_UG_MIDDLE, 69 };
  w->facilities[8] = (Facility){ FAC_ITEMBOX, 240.0f, 272.0f,
                                 FLOOR_UG_MIDDLE, 69 };
  w->facilities[9] = (Facility){ FAC_TYPEWRITER, 434.0f, 62.0f,
                                 FLOOR_2F, 54 };
  w->facilities[10] = (Facility){ FAC_ITEMBOX, 446.0f, 44.0f,
                                  FLOOR_2F, 54 };

  /* World files (ids 1..9; id 0 is the starter note) */
  static const struct {
    int file_id;
    float x, y;
    FloorId floor;
    int room;
  } file_tbl[WORLD_FILE_COUNT] = {
    { 1, 298.0f, 354.0f, FLOOR_B1, 10 },
    { 2, 570.0f, 180.0f, FLOOR_1F, 6 },
    { 3, 286.0f, 60.0f, FLOOR_2F, 32 },
    { 4, 414.0f, 224.0f, FLOOR_2F, 31 },
    { 5, 88.0f, 42.0f, FLOOR_1F, 19 },
    { 6, 232.0f, 46.0f, FLOOR_1F, 22 },
    { 7, 166.0f, 164.0f, FLOOR_1F, 23 },
    { 8, 182.0f, 182.0f, FLOOR_1F, 23 },
    { 9, 158.0f, 34.0f, FLOOR_2F, 34 },
    { 10, 108.0f, 118.0f, FLOOR_2F, 50 },
    { 11, 434.0f, 78.0f, FLOOR_2F, 54 },
    { 12, 454.0f, 96.0f, FLOOR_B1, 42 },
    { 13, 242.0f, 256.0f, FLOOR_UG_MIDDLE, 69 },
    { 14, 208.0f, 252.0f, FLOOR_3F, 60 },
    { 15, 408.0f, 80.0f, FLOOR_1F, 25 },
  };
  for (int i = 0; i < WORLD_FILE_COUNT; i++) {
    w->world_files[i] = (WorldFile){ file_tbl[i].file_id, file_tbl[i].x,
                                     file_tbl[i].y, file_tbl[i].floor,
                                     file_tbl[i].room, false };
  }

  /* Stair graphics */
  w->stairs[0] = (StairGraphic){ FLOOR_1F, 1, 212.0f, 320.0f, 246.0f, 340.0f, 11, false, 1, false };
  w->stairs[1] = (StairGraphic){ FLOOR_1F, 3, 368.0f, 320.0f, 405.0f, 340.0f, 12, false, -1, false };
  w->stairs[2] = (StairGraphic){ FLOOR_1F, 7, 588.0f, 22.0f, 624.0f, 38.0f, 12, true, -1, false };
  w->stairs[3] = (StairGraphic){ FLOOR_B1, 11, 588.0f, 22.0f, 624.0f, 38.0f, 13, false, 0, false };
  w->stairs[4] = (StairGraphic){ FLOOR_1F, 16, 256.0f, 78.0f, 278.0f, 136.0f, 16, false, -1, true };
  w->stairs[5] = (StairGraphic){ FLOOR_1F, 16, 352.0f, 78.0f, 374.0f, 136.0f, 16, false, -1, true };
  w->stairs[6] = (StairGraphic){ FLOOR_2F, 32, 256.0f, 78.0f, 278.0f, 136.0f, 16, false, 1, true };
  w->stairs[7] = (StairGraphic){ FLOOR_2F, 32, 352.0f, 78.0f, 374.0f, 136.0f, 16, false, 1, true };
  w->stairs[8] = (StairGraphic){ FLOOR_1F, 18, 194.0f, 2.0f, 220.0f, 18.0f, 8, false, 1, false };
  w->stairs[9] = (StairGraphic){ FLOOR_2F, 33, 168.0f, 18.0f, 186.0f, 42.0f, 8, false, -1, true };
  w->stairs[10] = (StairGraphic){ FLOOR_2F, 33, 210.0f, 18.0f, 226.0f, 42.0f, 8, false, -1, true };
  w->stairs[11] = (StairGraphic){ FLOOR_3F, 35, 168.0f, 18.0f, 186.0f, 42.0f, 8, false, -1, true };
  w->stairs[12] = (StairGraphic){ FLOOR_3F, 35, 210.0f, 18.0f, 226.0f, 42.0f, 8, false, -1, true };
  w->stairs[13] = (StairGraphic){ FLOOR_1F, 23, 230.0f, 172.0f, 248.0f, 186.0f, 6, false, 0, true };
  w->stairs[14] = (StairGraphic){ FLOOR_2F, 47, 176.0f, 186.0f, 206.0f, 202.0f, 10, false, 1, false };
  w->stairs[15] = (StairGraphic){ FLOOR_3F, 59, 176.0f, 186.0f, 206.0f, 202.0f, 10, false, -1, false };
  w->stairs[16] = (StairGraphic){ FLOOR_1F, 37, 534.0f, 38.0f, 552.0f, 76.0f, 12, false, -1, true };
  w->stairs[17] = (StairGraphic){ FLOOR_2F, 57, 534.0f, 32.0f, 552.0f, 76.0f, 12, false, 1, true };
  w->stairs[18] = (StairGraphic){ FLOOR_2F, 57, 552.0f, 32.0f, 570.0f, 76.0f, 12, false, -1, true };
  w->stairs[19] = (StairGraphic){ FLOOR_3F, 64, 552.0f, 32.0f, 570.0f, 76.0f, 12, false, 1, true };
  w->stairs[20] = (StairGraphic){ FLOOR_1F, 38, 580.0f, 6.0f, 622.0f, 22.0f, 12, false, 1, false };
  w->stairs[21] = (StairGraphic){ FLOOR_2F, 57, 580.0f, 6.0f, 622.0f, 22.0f, 12, false, -1, false };
  w->stairs[22] = (StairGraphic){ FLOOR_3F, 60, 166.0f, 206.0f, 210.0f, 218.0f, 12, false, 0, false };
  w->stairs[23] = (StairGraphic){ FLOOR_UG_MIDDLE, 66, 356.0f, 62.0f, 382.0f, 72.0f, 8, false, 0, false };
  w->stairs[24] = (StairGraphic){ FLOOR_UG_MIDDLE, 66, 378.0f, 72.0f, 390.0f, 118.0f, 12, false, 0, true };
  w->stairs[25] = (StairGraphic){ FLOOR_UG_MIDDLE, 66, 356.0f, 108.0f, 378.0f, 118.0f, 8, false, 0, false };
  w->stairs[26] = (StairGraphic){ FLOOR_UG_MIDDLE, 67, 142.0f, 86.0f, 154.0f, 118.0f, 10, false, 0, true };
  w->stairs[27] = (StairGraphic){ FLOOR_UG_UPPER, 65, 302.0f, 94.0f, 318.0f, 122.0f, 10, false, 0, true };
  w->stairs[28] = (StairGraphic){ FLOOR_1F, 37, 552.0f, 38.0f, 570.0f, 76.0f, 12, false, -1, true };
  w->stairs[29] = (StairGraphic){ FLOOR_3F, 64, 534.0f, 32.0f, 552.0f, 76.0f, 12, false, -1, true };
  w->stairs[30] = (StairGraphic){ FLOOR_3F, 59, 216.0f, 162.0f, 238.0f, 184.0f, 6, false, 0, true };
  w->stairs[31] = (StairGraphic){ FLOOR_UG_LOWER, 70, 356.0f, 108.0f, 378.0f, 118.0f, 8, false, 0, false };

  /* Unified hysteresis-protected stair links. */
  static const StairLink stair_link_tbl[STAIR_LINK_COUNT] = {
    { FLOOR_1F, 1, 230.0f, 320.0f, 246.0f, 340.0f, 0, 1, FLOOR_B1, true, 0.0f, 0.0f },
    { FLOOR_B1, 9, 212.0f, 320.0f, 224.0f, 340.0f, 0, -1, FLOOR_1F, true, 0.0f, 0.0f },
    { FLOOR_1F, 3, 368.0f, 320.0f, 384.0f, 340.0f, 0, -1, FLOOR_B1, true, 0.0f, 0.0f },
    { FLOOR_B1, 9, 390.0f, 320.0f, 405.0f, 340.0f, 0, 1, FLOOR_1F, true, 0.0f, 0.0f },
    { FLOOR_1F, 7, 588.0f, 22.0f, 604.0f, 38.0f, 0, -1, FLOOR_B1, true, 0.0f, 0.0f },
    { FLOOR_B1, 11, 610.0f, 22.0f, 626.0f, 38.0f, 0, 1, FLOOR_1F, true, 0.0f, 0.0f },
    { FLOOR_1F, 4, 598.0f, 218.0f, 612.0f, 233.0f, 0, -1, FLOOR_2F, true, 0.0f, 0.0f },
    { FLOOR_2F, 28, 616.0f, 218.0f, 631.0f, 233.0f, 0, 1, FLOOR_1F, true, 0.0f, 0.0f },
    { FLOOR_1F, 16, 256.0f, 78.0f, 278.0f, 106.0f, 1, -1, FLOOR_2F, true, 0.0f, 0.0f },
    { FLOOR_2F, 32, 256.0f, 112.0f, 278.0f, 136.0f, 1, 1, FLOOR_1F, true, 0.0f, 0.0f },
    { FLOOR_1F, 16, 352.0f, 78.0f, 374.0f, 106.0f, 1, -1, FLOOR_2F, true, 0.0f, 0.0f },
    { FLOOR_2F, 32, 352.0f, 112.0f, 374.0f, 136.0f, 1, 1, FLOOR_1F, true, 0.0f, 0.0f },
    { FLOOR_1F, 18, 206.0f, 2.0f, 220.0f, 18.0f, 0, 1, FLOOR_2F, false, 218.0f, 26.0f },
    { FLOOR_2F, 33, 210.0f, 18.0f, 226.0f, 26.0f, 1, -1, FLOOR_1F, false, 202.0f, 10.0f },
    { FLOOR_2F, 33, 168.0f, 18.0f, 186.0f, 27.0f, 1, -1, FLOOR_3F, true, 0.0f, 0.0f },
    { FLOOR_3F, 35, 168.0f, 32.0f, 186.0f, 42.0f, 1, 1, FLOOR_2F, true, 0.0f, 0.0f },
    { FLOOR_2F, 47, 194.0f, 186.0f, 206.0f, 202.0f, 0, 1, FLOOR_3F, true, 0.0f, 0.0f },
    { FLOOR_3F, 59, 176.0f, 186.0f, 188.0f, 202.0f, 0, -1, FLOOR_2F, true, 0.0f, 0.0f },
    { FLOOR_1F, 37, 552.0f, 56.0f, 570.0f, 76.0f, 1, 1, FLOOR_2F, true, 0.0f, 0.0f },
    { FLOOR_2F, 57, 552.0f, 32.0f, 570.0f, 48.0f, 1, -1, FLOOR_1F, true, 0.0f, 0.0f },
    { FLOOR_2F, 57, 534.0f, 32.0f, 552.0f, 48.0f, 1, -1, FLOOR_3F, true, 0.0f, 0.0f },
    { FLOOR_3F, 64, 534.0f, 56.0f, 552.0f, 76.0f, 1, 1, FLOOR_2F, true, 0.0f, 0.0f },
    { FLOOR_1F, 38, 602.0f, 6.0f, 622.0f, 22.0f, 0, 1, FLOOR_2F, true, 0.0f, 0.0f },
    { FLOOR_2F, 57, 580.0f, 6.0f, 598.0f, 22.0f, 0, -1, FLOOR_1F, true, 0.0f, 0.0f },
    { FLOOR_UG_MIDDLE, 66, 356.0f, 108.0f, 365.0f, 118.0f, 0, -1, FLOOR_UG_LOWER, true, 0.0f, 0.0f },
    { FLOOR_UG_LOWER, 70, 368.0f, 108.0f, 378.0f, 118.0f, 0, 1, FLOOR_UG_MIDDLE, true, 0.0f, 0.0f },
  };
  memcpy(w->stair_links, stair_link_tbl, sizeof(stair_link_tbl));

  /* Interactive portals (7 bidirectional pairs + 3F/2F roof ladder). */
  w->portals[0] = (PortalSpot){ 0, PORTAL_PASSAGE, FLOOR_1F, 16, 311.0f, 108.0f, FLOOR_UG_UPPER, 310.0f, 114.0f, "Secret Passage", 1 };
  w->portals[1] = (PortalSpot){ 1, PORTAL_PASSAGE, FLOOR_UG_UPPER, 65, 310.0f, 114.0f, FLOOR_1F, 311.0f, 108.0f, "Secret Passage", 1 };
  w->portals[2] = (PortalSpot){ 2, PORTAL_ELEVATOR, FLOOR_UG_UPPER, 65, 348.0f, 67.0f, FLOOR_UG_MIDDLE, 348.0f, 67.0f, "Elevator", 0 };
  w->portals[3] = (PortalSpot){ 3, PORTAL_ELEVATOR, FLOOR_UG_MIDDLE, 66, 348.0f, 67.0f, FLOOR_UG_UPPER, 348.0f, 67.0f, "Elevator", 0 };
  w->portals[4] = (PortalSpot){ 4, PORTAL_LADDER, FLOOR_UG_MIDDLE, 67, 266.0f, 138.0f, FLOOR_UG_LOWER, 266.0f, 138.0f, "Ladder", 0 };
  w->portals[5] = (PortalSpot){ 5, PORTAL_LADDER, FLOOR_UG_LOWER, 68, 266.0f, 138.0f, FLOOR_UG_MIDDLE, 266.0f, 138.0f, "Ladder", 0 };
  w->portals[6] = (PortalSpot){ 6, PORTAL_LADDER, FLOOR_UG_LOWER, 68, 216.0f, 94.0f, FLOOR_UG_MIDDLE, 216.0f, 94.0f, "Ladder", 0 };
  w->portals[7] = (PortalSpot){ 7, PORTAL_LADDER, FLOOR_UG_MIDDLE, 67, 216.0f, 94.0f, FLOOR_UG_LOWER, 216.0f, 94.0f, "Ladder", 0 };
  w->portals[8] = (PortalSpot){ 8, PORTAL_LADDER, FLOOR_UG_MIDDLE, 69, 244.0f, 218.0f, FLOOR_B1, 206.0f, 262.0f, "Ladder", 0 };
  w->portals[9] = (PortalSpot){ 9, PORTAL_LADDER, FLOOR_B1, 39, 206.0f, 262.0f, FLOOR_UG_MIDDLE, 244.0f, 218.0f, "Ladder", 0 };
  w->portals[10] = (PortalSpot){ 10, PORTAL_ELEVATOR, FLOOR_B1, 40, 259.0f, 18.0f, FLOOR_2F, 259.0f, 18.0f, "Express Elevator", 2 };
  w->portals[11] = (PortalSpot){ 11, PORTAL_ELEVATOR, FLOOR_2F, 53, 259.0f, 18.0f, FLOOR_B1, 259.0f, 18.0f, "Express Elevator", 2 };
  w->portals[12] = (PortalSpot){ 12, PORTAL_LADDER, FLOOR_2F, 47, 145.0f, 102.0f, FLOOR_3F, 145.0f, 102.0f, "Ladder", 0 };
  w->portals[13] = (PortalSpot){ 13, PORTAL_LADDER, FLOOR_3F, 59, 145.0f, 102.0f, FLOOR_2F, 145.0f, 102.0f, "Ladder", 0 };
  w->portals[14] = (PortalSpot){ 14, PORTAL_LADDER, FLOOR_3F, 64, 548.0f, 120.0f, FLOOR_2F, 548.0f, 120.0f, "Ladder", 0 };
  w->portals[15] = (PortalSpot){ 15, PORTAL_LADDER, FLOOR_2F, 57, 548.0f, 120.0f, FLOOR_3F, 548.0f, 120.0f, "Ladder", 0 };

  /* Extra walls (interior partitions & visible stair outer rails) */
  static const ExtraWall ew_tbl[EXTRA_WALL_COUNT] = {
    /* 1F */
    { FLOOR_1F, 3, { 506.0f, 320.0f, 506.0f, 336.0f, 0 } },
    { FLOOR_1F, 3, { 506.0f, 354.0f, 506.0f, 374.0f, 0 } },
    { FLOOR_1F, 8, { 582.0f, 106.0f, 608.0f, 106.0f, 0 } },
    { FLOOR_1F, 8, { 618.0f, 106.0f, 626.0f, 106.0f, 0 } },
    { FLOOR_1F, 12, { 406.0f, 230.0f, 444.0f, 230.0f, 0 } },
    { FLOOR_1F, 12, { 456.0f, 230.0f, 464.0f, 230.0f, 0 } },
    { FLOOR_1F, 12, { 464.0f, 230.0f, 464.0f, 258.0f, 0 } },
    { FLOOR_1F, 16, { 284.0f, 210.0f, 284.0f, 188.0f, 0 } },
    { FLOOR_1F, 16, { 284.0f, 188.0f, 292.0f, 180.0f, 0 } },
    { FLOOR_1F, 16, { 292.0f, 180.0f, 330.0f, 180.0f, 0 } },
    { FLOOR_1F, 16, { 330.0f, 180.0f, 338.0f, 188.0f, 0 } },
    { FLOOR_1F, 16, { 338.0f, 188.0f, 338.0f, 210.0f, 0 } },
    { FLOOR_1F, 16, { 248.0f, 252.0f, 274.0f, 252.0f, 0 } },
    { FLOOR_1F, 16, { 348.0f, 252.0f, 374.0f, 252.0f, 0 } },
    { FLOOR_1F, 16, { 256.0f, 78.0f, 256.0f, 136.0f, 0 } },
    { FLOOR_1F, 16, { 278.0f, 78.0f, 278.0f, 136.0f, 0 } },
    { FLOOR_1F, 16, { 352.0f, 78.0f, 352.0f, 136.0f, 0 } },
    { FLOOR_1F, 16, { 374.0f, 78.0f, 374.0f, 136.0f, 0 } },
    { FLOOR_1F, 16, { 278.0f, 78.0f, 302.0f, 92.0f, 0 } },
    { FLOOR_1F, 16, { 302.0f, 92.0f, 320.0f, 92.0f, 0 } },
    { FLOOR_1F, 16, { 320.0f, 92.0f, 352.0f, 78.0f, 0 } },
    { FLOOR_1F, 17, { 204.0f, 232.0f, 204.0f, 266.0f, 0 } },
    { FLOOR_1F, 18, { 106.0f, 200.0f, 134.0f, 200.0f, 0 } },
    { FLOOR_1F, 18, { 24.0f, 166.0f, 29.0f, 166.0f, 0 } },
    { FLOOR_1F, 18, { 41.0f, 166.0f, 46.0f, 166.0f, 0 } },
    { FLOOR_1F, 18, { 194.0f, 18.0f, 220.0f, 18.0f, 0 } },
    { FLOOR_1F, 21, { 132.0f, 102.0f, 150.0f, 102.0f, 0 } },
    { FLOOR_1F, 21, { 150.0f, 102.0f, 150.0f, 116.0f, 0 } },
    { FLOOR_1F, 22, { 212.0f, 86.0f, 238.0f, 86.0f, 0 } },
    { FLOOR_1F, 23, { 134.0f, 204.0f, 160.0f, 204.0f, 0 } },
    { FLOOR_1F, 23, { 230.0f, 152.0f, 230.0f, 186.0f, 0 } },
    { FLOOR_1F, 27, { 414.0f, -34.0f, 482.0f, -34.0f, 0 } },
    { FLOOR_1F, 37, { 534.0f, 38.0f, 534.0f, 76.0f, 0 } },
    { FLOOR_1F, 37, { 552.0f, 38.0f, 552.0f, 76.0f, 0 } },
    { FLOOR_1F, 37, { 570.0f, 28.0f, 570.0f, 76.0f, 0 } },
    { FLOOR_1F, 38, { 580.0f, 6.0f, 622.0f, 6.0f, 0 } },
    { FLOOR_1F, 38, { 580.0f, 22.0f, 622.0f, 22.0f, 0 } },
    /* 2F */
    { FLOOR_2F, 32, { 256.0f, 78.0f, 256.0f, 136.0f, 0 } },
    { FLOOR_2F, 32, { 278.0f, 78.0f, 278.0f, 136.0f, 0 } },
    { FLOOR_2F, 32, { 352.0f, 78.0f, 352.0f, 136.0f, 0 } },
    { FLOOR_2F, 32, { 374.0f, 78.0f, 374.0f, 136.0f, 0 } },
    { FLOOR_2F, 32, { 278.0f, 78.0f, 302.0f, 92.0f, -1 } },
    { FLOOR_2F, 32, { 302.0f, 92.0f, 320.0f, 92.0f, -1 } },
    { FLOOR_2F, 32, { 320.0f, 92.0f, 352.0f, 78.0f, -1 } },
    { FLOOR_2F, 34, { 86.0f, 2.0f, 86.0f, 42.0f, 0 } },
    { FLOOR_2F, 47, { 140.0f, 62.0f, 140.0f, 108.0f, 0 } },
    { FLOOR_2F, 47, { 124.0f, 108.0f, 140.0f, 108.0f, 0 } },
    { FLOOR_2F, 47, { 140.0f, 122.0f, 140.0f, 134.0f, 0 } },
    { FLOOR_2F, 47, { 124.0f, 122.0f, 140.0f, 122.0f, 0 } },
    { FLOOR_2F, 47, { 124.0f, 134.0f, 140.0f, 134.0f, 0 } },
    { FLOOR_2F, 47, { 166.0f, 122.0f, 204.0f, 122.0f, 0 } },
    { FLOOR_2F, 47, { 166.0f, 134.0f, 204.0f, 134.0f, 0 } },
    { FLOOR_2F, 47, { 166.0f, 122.0f, 166.0f, 134.0f, 0 } },
    { FLOOR_2F, 47, { 204.0f, 122.0f, 204.0f, 134.0f, 0 } },
    { FLOOR_2F, 47, { 224.0f, 122.0f, 224.0f, 134.0f, 0 } },
    { FLOOR_2F, 47, { 224.0f, 122.0f, 240.0f, 122.0f, 0 } },
    { FLOOR_2F, 47, { 224.0f, 134.0f, 240.0f, 134.0f, 0 } },
    { FLOOR_2F, 47, { 137.0f, 190.0f, 137.0f, 204.0f, 0 } },
    { FLOOR_2F, 47, { 124.0f, 190.0f, 137.0f, 190.0f, 0 } },
    { FLOOR_2F, 47, { 176.0f, 186.0f, 206.0f, 186.0f, 0 } },
    { FLOOR_2F, 48, { 166.0f, 204.0f, 166.0f, 218.0f, 0 } },
    { FLOOR_2F, 48, { 166.0f, 252.0f, 166.0f, 266.0f, 0 } },
    { FLOOR_2F, 50, { 86.0f, 92.0f, 86.0f, 116.0f, 0 } },
    { FLOOR_2F, 50, { 46.0f, 136.0f, 78.0f, 136.0f, 0 } },
    { FLOOR_2F, 50, { 46.0f, 174.0f, 76.0f, 174.0f, 0 } },
    { FLOOR_2F, 50, { 76.0f, 174.0f, 76.0f, 216.0f, 0 } },
    { FLOOR_2F, 57, { 534.0f, 32.0f, 534.0f, 76.0f, 0 } },
    { FLOOR_2F, 57, { 552.0f, 32.0f, 552.0f, 76.0f, 0 } },
    { FLOOR_2F, 57, { 570.0f, 32.0f, 570.0f, 92.0f, 0 } },
    { FLOOR_2F, 57, { 542.0f, 92.0f, 570.0f, 92.0f, 0 } },
    { FLOOR_2F, 57, { 542.0f, 92.0f, 542.0f, 128.0f, 0 } },
    { FLOOR_2F, 57, { 580.0f, 22.0f, 622.0f, 22.0f, 0 } },
    /* 3F */
    { FLOOR_3F, 58, { 46.0f, 166.0f, 124.0f, 166.0f, 0 } },
    { FLOOR_3F, 59, { 176.0f, 186.0f, 206.0f, 186.0f, 0 } },
    { FLOOR_3F, 60, { 156.0f, 224.0f, 186.0f, 224.0f, 0 } },
    { FLOOR_3F, 60, { 156.0f, 244.0f, 186.0f, 244.0f, 0 } },
    { FLOOR_3F, 60, { 156.0f, 224.0f, 156.0f, 244.0f, 0 } },
    { FLOOR_3F, 60, { 186.0f, 224.0f, 186.0f, 228.0f, 0 } },
    { FLOOR_3F, 60, { 186.0f, 240.0f, 186.0f, 244.0f, 0 } },
    { FLOOR_3F, 64, { 534.0f, 20.0f, 534.0f, 76.0f, 0 } },
    { FLOOR_3F, 64, { 552.0f, 32.0f, 552.0f, 76.0f, 0 } },
    { FLOOR_3F, 64, { 496.0f, 104.0f, 560.0f, 104.0f, 0 } },
    { FLOOR_3F, 35, { 168.0f, 18.0f, 168.0f, 42.0f, 0 } },
    /* B1 */
    { FLOOR_B1, 39, { 180.0f, 112.0f, 314.0f, 112.0f, 0 } },
    { FLOOR_B1, 40, { 250.0f, 32.0f, 336.0f, 32.0f, 0 } },
    { FLOOR_B1, 42, { 406.0f, 52.0f, 406.0f, 132.0f, 0 } },
    { FLOOR_B1, 44, { 466.0f, 208.0f, 466.0f, 272.0f, 0 } },
    { FLOOR_B1, 46, { 562.0f, 112.0f, 600.0f, 112.0f, 0 } },
    { FLOOR_B1, 46, { 562.0f, 158.0f, 600.0f, 158.0f, 0 } },
    { FLOOR_B1, 46, { 562.0f, 112.0f, 562.0f, 158.0f, 0 } },
    { FLOOR_B1, 46, { 600.0f, 112.0f, 600.0f, 158.0f, 0 } },
    /* Underground Facility */
    { FLOOR_UG_MIDDLE, 66, { 356.0f, 72.0f, 378.0f, 72.0f, 0 } },
    { FLOOR_UG_MIDDLE, 66, { 378.0f, 72.0f, 378.0f, 108.0f, 0 } },
    { FLOOR_UG_MIDDLE, 66, { 356.0f, 108.0f, 378.0f, 108.0f, 0 } },
    { FLOOR_UG_LOWER, 70, { 390.0f, 70.0f, 390.0f, 112.0f, 0 } },
  };
  memcpy(w->extra_walls, ew_tbl, sizeof(ew_tbl));

  /* Boardable windows */
  static const struct {
    float x, y;
    FloorId floor;
    int room;
  } win_tbl[WINDOW_COUNT] = {
    { 645.0f, 50.0f, FLOOR_1F, 7 },
    { 645.0f, 80.0f, FLOOR_1F, 7 },
    { 645.0f, 128.0f, FLOOR_1F, 7 },
    { 645.0f, 160.0f, FLOOR_1F, 7 },
    { 24.0f, 100.0f, FLOOR_1F, 18 },
    { 24.0f, 160.0f, FLOOR_1F, 18 },
    { 24.0f, 215.0f, FLOOR_1F, 18 },
  };
  for (int i = 0; i < WINDOW_COUNT; i++) {
    w->windows[i] = (WindowSpot){ win_tbl[i].x, win_tbl[i].y,
                                  win_tbl[i].floor, win_tbl[i].room,
                                  false, false };
  }

  /* Puzzles, safes, dial locks & landmarks */
  setup_puzzle(&w->puzzles[0], 0, PUZ_DIAL, FLOOR_1F, 23, 178.0f, 174.0f,
               "Dial Lock");
  strcpy(w->puzzles[0].code, "NED");
  setup_puzzle(&w->puzzles[1], 1, PUZ_DIAL, FLOOR_1F, 23, 192.0f, 174.0f,
               "Dial Lock");
  strcpy(w->puzzles[1].code, "MRG");
  setup_puzzle(&w->puzzles[2], 2, PUZ_DIAL, FLOOR_2F, 34, 148.0f, 12.0f,
               "Dial Lock");
  strcpy(w->puzzles[2].code, "CAP");
  w->puzzles[2].reward1 = ITEM_FLAME_ROUNDS;
  w->puzzles[2].reward1_count = 2;
  setup_puzzle(&w->puzzles[3], 3, PUZ_DIAL, FLOOR_3F, 35, 136.0f, 52.0f,
               "Dial Lock");
  strcpy(w->puzzles[3].code, "DCM");
  w->puzzles[3].reward1 = ITEM_SMG_AMMO;
  w->puzzles[3].reward1_count = 100;
  setup_puzzle(&w->puzzles[4], 4, PUZ_SAFE, FLOOR_1F, 23, 146.0f, 224.0f,
               "Safe");
  w->puzzles[4].steps[0] = -9;
  w->puzzles[4].steps[1] = 15;
  w->puzzles[4].steps[2] = -7;
  w->puzzles[4].reward1 = ITEM_HIP_POUCH;
  w->puzzles[4].reward1_count = 1;
  setup_puzzle(&w->puzzles[5], 5, PUZ_SAFE, FLOOR_2F, 31, 458.0f, 226.0f,
               "Safe");
  w->puzzles[5].steps[0] = -6;
  w->puzzles[5].steps[1] = 2;
  w->puzzles[5].steps[2] = -11;
  w->puzzles[5].reward1 = ITEM_HIGH_CAP_MAG;
  w->puzzles[5].reward1_count = 1;
  setup_puzzle(&w->puzzles[6], 6, PUZ_KEYCARD, FLOOR_1F, 21, 158.0f, 28.0f,
               "Weapons Locker");
  w->puzzles[6].reward1 = ITEM_GM79;
  w->puzzles[6].reward1_count = 1;
  w->puzzles[6].reward2 = ITEM_FLAME_ROUNDS;
  w->puzzles[6].reward2_count = 2;
  setup_puzzle(&w->puzzles[7], 7, PUZ_GODDESS, FLOOR_1F, 16, 311.0f, 108.0f,
               "Goddess Statue");
  setup_puzzle(&w->puzzles[8], 8, PUZ_DIAL, FLOOR_2F, 32, 316.0f, 58.0f,
               "Lion Statue");
  strcpy(w->puzzles[8].code, "CRN");
  w->puzzles[8].reward1 = ITEM_LION_MEDALLION;
  w->puzzles[8].reward1_count = 1;
  setup_puzzle(&w->puzzles[9], 9, PUZ_ART_STATUE, FLOOR_2F, 30, 532.0f, 222.0f,
               "Statue");
  w->puzzles[9].reward1 = ITEM_SCEPTER;
  w->puzzles[9].reward1_count = 1;
  setup_puzzle(&w->puzzles[10], 10, PUZ_INFO, FLOOR_1F, 22, 224.0f, 110.0f,
               "Darkroom Sink");
  w->puzzles[10].info_msg = "Used for developing film rolls.";
  setup_puzzle(&w->puzzles[11], 11, PUZ_INFO, FLOOR_2F, 29, 530.0f, 144.0f,
               "Valve Handle Slot");
  w->puzzles[11].info_msg = "A Valve Handle is required.";
  w->puzzles[11].solved = true;
  setup_puzzle(&w->puzzles[12], 12, PUZ_VALVE, FLOOR_2F, 34, 96.0f, 22.0f,
               "Steam Pipe");
  setup_puzzle(&w->puzzles[13], 13, PUZ_FUSEBOX, FLOOR_1F, 5, 384.0f, 240.0f,
               "Fuse Box");
  setup_puzzle(&w->puzzles[14], 14, PUZ_DIAL, FLOOR_2F, 48, 172.0f, 232.0f,
               "Unicorn Statue");
  strcpy(w->puzzles[14].code, "TWI");
  w->puzzles[14].reward1 = ITEM_UNICORN_MEDALLION;
  w->puzzles[14].reward1_count = 1;
  setup_puzzle(&w->puzzles[15], 15, PUZ_DIAL, FLOOR_3F, 58, 86.0f, 200.0f,
               "Maiden Statue");
  strcpy(w->puzzles[15].code, "RAM");
  w->puzzles[15].reward1 = ITEM_MAIDEN_MEDALLION;
  w->puzzles[15].reward1_count = 1;
  setup_puzzle(&w->puzzles[16], 16, PUZ_C4, FLOOR_3F, 58, 86.0f, 158.0f,
               "C4 Barricade");
  setup_puzzle(&w->puzzles[17], 17, PUZ_STARS_PC, FLOOR_2F, 50, 68.0f, 114.0f,
               "PC");
  setup_puzzle(&w->puzzles[18], 18, PUZ_JACK, FLOOR_2F, 47, 184.0f, 114.0f,
               "Bookcase Jack");
  setup_puzzle(&w->puzzles[19], 19, PUZ_ELEV_POWER, FLOOR_B1, 40, 324.0f,
               54.0f, "Elevator Power Lever");
  setup_puzzle(&w->puzzles[20], 20, PUZ_FIRE_VALVE, FLOOR_2F, 57, 596.0f,
               98.0f, "Water Valve");
  setup_puzzle(&w->puzzles[21], 21, PUZ_CLOCK, FLOOR_3F, 60, 200.0f, 222.0f,
               "Clock Mechanism");
  w->puzzles[21].reward1 = ITEM_BOXED_ELEC_PART;
  w->puzzles[21].reward1_count = 1;
  setup_puzzle(&w->puzzles[22], 22, PUZ_POWER_PANEL, FLOOR_2F, 55, 430.0f,
               146.0f, "Power Panel");
  setup_puzzle(&w->puzzles[23], 23, PUZ_CARD_READER, FLOOR_B1, 39, 310.0f,
               118.0f, "Card Reader");
  setup_puzzle(&w->puzzles[24], 24, PUZ_INFO, FLOOR_1F, 38, 500.0f, -14.0f,
               "Boiler Room Sign");
  w->puzzles[24].info_msg = "The boiler room door is jammed open.";
  w->puzzles[24].solved = true;
  setup_puzzle(&w->puzzles[25], 25, PUZ_INFO, FLOOR_UG_LOWER, 68, 166.0f,
               82.0f, "Machinery Console");
  w->puzzles[25].info_msg = "The machinery has gone quiet.";

  w->puzzles[0].required_file = 8;
  w->puzzles[1].required_file = 8;
  w->puzzles[2].required_file = 5;
  w->puzzles[3].required_file = 12;
  w->puzzles[4].required_file = 10;
  w->puzzles[5].required_file = 15;
  w->puzzles[8].required_file = 3;
  w->puzzles[14].required_file = 3;
  w->puzzles[15].required_file = 3;

  for (int i = 0; i < ROOM_COUNT; i++) {
    w->rooms[i].search_mix =
        world_room_uncollected(w, i) > 0 ? 1.0f : 0.0f;
  }
}

int world_room_uncollected(const World *w, int room_id) {
  int n = 0;
  for (int i = 0; i < WORLD_ITEM_COUNT; i++) {
    if (!w->items[i].collected && w->items[i].room_id == room_id) {
      n++;
    }
  }
  for (int i = 0; i < PUZZLE_COUNT; i++) {
    const PuzzleSpot *p = &w->puzzles[i];
    if (!p->solved && p->room_id == room_id &&
        (p->kind == PUZ_DIAL || p->kind == PUZ_SAFE ||
         p->kind == PUZ_KEYCARD)) {
      n++;
    }
  }
  return n;
}

static bool in_2f_balcony_notch(float x, float y) {
  if (x < 278.0f - EPS || x > 352.0f + EPS || y < 78.0f - EPS ||
      y > 92.0f + EPS) {
    return false;
  }
  float ymax = (x < 302.0f)
                   ? (78.0f + (x - 278.0f) * (14.0f / 24.0f))
                   : ((x <= 320.0f)
                          ? 92.0f
                          : (78.0f + (352.0f - x) * (14.0f / 32.0f)));
  return y <= ymax + EPS;
}

int world_room_at(const World *w, FloorId floor, float x, float y) {
  if (floor == FLOOR_2F && in_2f_balcony_notch(x, y)) {
    return 32;
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != floor) {
      continue;
    }
    for (int k = 0; k < r->nrects; k++) {
      if (rect_contains_pt(&r->rects[k], x, y)) {
        return i;
      }
    }
  }
  return -1;
}

bool world_in_walkable(const World *w, FloorId floor, float x, float y) {
  if (floor == FLOOR_2F && in_2f_balcony_notch(x, y)) {
    return true;
  }
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != floor) {
      continue;
    }
    for (int k = 0; k < r->nrects; k++) {
      if (rect_contains_pt(&r->rects[k], x, y)) {
        return true;
      }
    }
  }
  return false;
}

int world_build_collision(const World *w, FloorId floor, const Door *doors,
                          WallSeg *out, int max_walls) {
  int n = 0;
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != floor) {
      continue;
    }
    for (int k = 0; k < r->nwalls && n < max_walls; k++) {
      out[n++] = r->walls[k];
    }
  }
  for (int i = 0; i < EXTRA_WALL_COUNT && n < max_walls; i++) {
    if (w->extra_walls[i].floor == floor) {
      out[n++] = w->extra_walls[i].seg;
    }
  }
  for (int i = 0; i < CONTAINER_COUNT && n + 4 <= max_walls; i++) {
    const Container *c = &w->containers[i];
    if (c->floor != floor) {
      continue;
    }
    out[n++] = (WallSeg){ c->x0, c->y0, c->x1, c->y0, 0 };
    out[n++] = (WallSeg){ c->x1, c->y0, c->x1, c->y1, 0 };
    out[n++] = (WallSeg){ c->x0, c->y1, c->x1, c->y1, 0 };
    out[n++] = (WallSeg){ c->x0, c->y0, c->x0, c->y1, 0 };
  }
  /* Stair outer rail/wall & closed-end cap collision per floor. */
  static const WallSeg stair_collision_1f[] = {
    { 588.0f, 22.0f, 588.0f, 38.0f, 0 },    /* Break Room left rail */
    { 588.0f, 38.0f, 626.0f, 38.0f, 0 },    /* Break Room bottom rail */
    { 598.0f, 218.0f, 645.0f, 218.0f, 0 },  /* Fire Escape top outer rail to wall */
    { 598.0f, 233.0f, 631.0f, 233.0f, 0 },  /* Fire Escape inner south rail */
    { 631.0f, 233.0f, 631.0f, 248.0f, 0 },  /* Fire Escape inner west rail */
    { 598.0f, 218.0f, 598.0f, 233.0f, 0 },  /* Fire Escape west rail cap */
    { 256.0f, 78.0f, 278.0f, 78.0f, 0 },    /* Main Hall west stair top */
    { 352.0f, 78.0f, 374.0f, 78.0f, 0 },    /* Main Hall east stair top */
    { 552.0f, 76.0f, 570.0f, 76.0f, 0 },    /* East stairwell 1F east lane south cap */
    { 220.0f, 2.0f, 220.0f, 18.0f, 0 },     /* West stairwell 1F east end cap */
    { 580.0f, 6.0f, 622.0f, 6.0f, 0 },      /* Back Yard / Roof stair top rail */
    { 580.0f, 22.0f, 622.0f, 22.0f, 0 },    /* Back Yard / Roof stair south rail */
    { 622.0f, 6.0f, 622.0f, 22.0f, 0 }      /* Back Yard / Roof stair east cap */
  };
  static const WallSeg stair_collision_2f[] = {
    { 631.0f, 218.0f, 631.0f, 233.0f, 0 },  /* Fire Escape east rail cap */
    { 631.0f, 248.0f, 645.0f, 248.0f, 0 },  /* Fire Escape lower shaft cap */
    { 168.0f, 18.0f, 186.0f, 18.0f, 0 },    /* West stairwell 2F west top */
    { 210.0f, 18.0f, 226.0f, 18.0f, 0 },    /* West stairwell 2F east top */
    { 206.0f, 186.0f, 206.0f, 204.0f, 0 },  /* Library stairs 2F east cap */
    { 534.0f, 32.0f, 552.0f, 32.0f, 0 },    /* East stairwell 2F west lane north cap */
    { 552.0f, 32.0f, 570.0f, 32.0f, 0 },    /* East stairwell 2F east lane north cap */
    { 580.0f, 6.0f, 622.0f, 6.0f, 0 },      /* Back Yard / Roof stair top rail */
    { 580.0f, 6.0f, 580.0f, 22.0f, 0 }      /* Back Yard / Roof stair west cap */
  };
  static const WallSeg stair_collision_3f[] = {
    { 168.0f, 42.0f, 186.0f, 42.0f, 0 },    /* West stairwell 3F west flight south cap */
    { 176.0f, 186.0f, 176.0f, 204.0f, 0 },  /* Library stairs 3F west cap */
    { 534.0f, 76.0f, 552.0f, 76.0f, 0 }     /* East stairwell 3F west lane south cap */
  };
  static const WallSeg stair_collision_ug_mid[] = {
    { 340.0f, 108.0f, 356.0f, 108.0f, 0 },
    { 354.0f, 108.0f, 354.0f, 118.0f, 0 }
  };
  static const WallSeg stair_collision_ug_low[] = {
    { 356.0f, 108.0f, 378.0f, 108.0f, 0 },
    { 378.0f, 108.0f, 378.0f, 118.0f, 0 }
  };
  if (floor == FLOOR_1F) {
    int nsc = (int)(sizeof(stair_collision_1f) /
                    sizeof(stair_collision_1f[0]));
    for (int i = 0; i < nsc && n < max_walls; i++) {
      out[n++] = stair_collision_1f[i];
    }
  } else if (floor == FLOOR_2F) {
    int nsc = (int)(sizeof(stair_collision_2f) /
                    sizeof(stair_collision_2f[0]));
    for (int i = 0; i < nsc && n < max_walls; i++) {
      out[n++] = stair_collision_2f[i];
    }
  } else if (floor == FLOOR_3F) {
    int nsc = (int)(sizeof(stair_collision_3f) /
                    sizeof(stair_collision_3f[0]));
    for (int i = 0; i < nsc && n < max_walls; i++) {
      out[n++] = stair_collision_3f[i];
    }
  } else if (floor == FLOOR_UG_MIDDLE) {
    int nsc = (int)(sizeof(stair_collision_ug_mid) /
                    sizeof(stair_collision_ug_mid[0]));
    for (int i = 0; i < nsc && n < max_walls; i++) {
      out[n++] = stair_collision_ug_mid[i];
    }
  } else if (floor == FLOOR_UG_LOWER) {
    int nsc = (int)(sizeof(stair_collision_ug_low) /
                    sizeof(stair_collision_ug_low[0]));
    for (int i = 0; i < nsc && n < max_walls; i++) {
      out[n++] = stair_collision_ug_low[i];
    }
  }
  for (int i = 0; i < DOOR_COUNT; i++) {
    const Door *d = &doors[i];
    if (d->floor != floor || d->state != DOOR_UNLOCKED || !d->has_gap) {
      continue;
    }
    for (int g = 0; g < d->ngaps; g++) {
      if (n < MAX_FLOOR_WALLS - 40) {
        subtract_gap_from_walls(out, &n, &d->gaps[g]);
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
  if (!world_in_walkable(w, floor, x, y)) {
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
  if (dx != 0.0f) {
    float nx = *x + dx;
    if (world_circle_valid(w, floor, nx, *y, radius, walls, nwalls)) {
      *x = nx;
    }
  }
  if (dy != 0.0f) {
    float ny = *y + dy;
    if (world_circle_valid(w, floor, *x, ny, radius, walls, nwalls)) {
      *y = ny;
    }
  }
  if (out_moved_x) *out_moved_x = *x - ox;
  if (out_moved_y) *out_moved_y = *y - oy;
  return (*x != ox) || (*y != oy);
}
