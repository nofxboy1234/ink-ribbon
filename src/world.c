#include "world.h"

#include <math.h>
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
  p->reward1 = ITEM_NONE;
  p->reward2 = ITEM_NONE;
}

#include "world_entities_data.h"

const MapTri *world_map_tris(int *out_count) {
  if (out_count) {
    *out_count = MAP_TRI_COUNT;
  }
  return g_map_tris;
}

const MapWall *world_map_walls(int *out_count) {
  if (out_count) {
    *out_count = MAP_WALL_COUNT;
  }
  return g_map_walls;
}

const MapWall *world_floor_walls(FloorId floor, int *out_count) {
  if ((int)floor < 0 || (int)floor >= FLOOR_COUNT) {
    if (out_count) {
      *out_count = 0;
    }
    return NULL;
  }
  if (out_count) {
    *out_count = g_floor_wall_count[floor];
  }
  return &g_map_walls[g_floor_wall_start[floor]];
}

void world_init(World *w) {
  memset(w, 0, sizeof(*w));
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
    r->tri_start = s->tri_start;
    r->tri_count = s->tri_count;
    r->bx0 = s->bx0;
    r->by0 = s->by0;
    r->bx1 = s->bx1;
    r->by1 = s->by1;
    r->revealed = r->initially_revealed;
    r->reveal = r->revealed ? 1.0f : 0.0f;
    r->outlined = false;
    r->search_mix = 0.0f;
  }
  world_init_entities(w);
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

/* ------------------------------------------------------------------ */
/* Exact 4K triangle geometry                                          */
/* ------------------------------------------------------------------ */

static bool point_in_tri(const MapTri *t, float x, float y) {
  float area = (t->x1 - t->x0) * (t->y2 - t->y0) -
               (t->x2 - t->x0) * (t->y1 - t->y0);
  if (fabsf(area) < 1e-7f) {
    return false;
  }
  float d0 = (t->x1 - t->x0) * (y - t->y0) -
             (t->y1 - t->y0) * (x - t->x0);
  float d1 = (t->x2 - t->x1) * (y - t->y1) -
             (t->y2 - t->y1) * (x - t->x1);
  float d2 = (t->x0 - t->x2) * (y - t->y2) -
             (t->y0 - t->y2) * (x - t->x2);
  const float eps = -1e-4f;
  if (area > 0.0f) {
    return d0 >= eps && d1 >= eps && d2 >= eps;
  }
  return d0 <= -eps && d1 <= -eps && d2 <= -eps;
}

static bool tri_room_contains(const Room *r, float x, float y) {
  if (r->outline_only || r->tri_count <= 0) {
    return false;
  }
  if (x < r->bx0 - 0.2f || x > r->bx1 + 0.2f ||
      y < r->by0 - 0.2f || y > r->by1 + 0.2f) {
    return false;
  }
  for (int k = 0; k < r->tri_count; k++) {
    if (point_in_tri(&g_map_tris[r->tri_start + k], x, y)) {
      return true;
    }
  }
  return false;
}

#define DOOR_PASSAGE_REACH 12.0f

static bool in_unlocked_door_passage(const World *w, FloorId floor,
                                     float x, float y) {
  for (int i = 0; i < DOOR_COUNT; i++) {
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

static int exact_room_at(const World *w, FloorId floor, float x, float y) {
  for (int i = 0; i < ROOM_COUNT; i++) {
    const Room *r = &w->rooms[i];
    if (r->floor != floor) {
      continue;
    }
    if (tri_room_contains(r, x, y)) {
      return i;
    }
  }
  return -1;
}

int world_room_at(const World *w, FloorId floor, float x, float y) {
  int room = exact_room_at(w, floor, x, y);
  if (room >= 0) {
    return room;
  }
  for (int i = 0; i < DOOR_COUNT; i++) {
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
      if (d->room_a >= 0 && d->room_a < ROOM_COUNT &&
          !w->rooms[d->room_a].outline_only) {
        return d->room_a;
      }
      if (d->room_b >= 0 && d->room_b < ROOM_COUNT &&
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

/* ------------------------------------------------------------------ */
/* Collision building                                                  */
/* ------------------------------------------------------------------ */

#define GAP_POS_TOL 2.8f
/* Some traced door recesses (e.g. Back Yard Gate) sit deeper than the
 * nominal 2.8 unit opening tolerance; 4.8 still leaves unrelated room
 * walls untouched while opening both sides of every doorway. */
#define GAP_WALL_TOL 4.8f

static void seg_push(WallSeg *arr, int *m, int cap, WallSeg s) {
  if (*m < cap) {
    arr[(*m)++] = s;
  }
}

static void subtract_gap_from_walls(WallSeg *walls, int *n, int cap,
                                    const Gap *g) {
  WallSeg tmp[MAX_FLOOR_WALLS + 128];
  int out_cap = cap;
  if (out_cap > MAX_FLOOR_WALLS + 128) {
    out_cap = MAX_FLOOR_WALLS + 128;
  }
  int m = 0;
  for (int i = 0; i < *n; i++) {
    WallSeg w = walls[i];
    float adx = fabsf(w.x1 - w.x0);
    float ady = fabsf(w.y1 - w.y0);
    if (g->horiz) {
      if (ady > adx + 1e-4f) {
        seg_push(tmp, &m, out_cap, w);
        continue;
      }
      if (fabsf(w.y0 - g->pos) > GAP_WALL_TOL ||
          fabsf(w.y1 - g->pos) > GAP_WALL_TOL) {
        seg_push(tmp, &m, out_cap, w);
        continue;
      }
      float lo = ir_minf(w.x0, w.x1);
      float hi = ir_maxf(w.x0, w.x1);
      if (hi <= g->a0 + EPS || lo >= g->a1 - EPS) {
        seg_push(tmp, &m, out_cap, w);
        continue;
      }
      float xl, yl, xh, yh;
      if (w.x0 <= w.x1) {
        xl = w.x0; yl = w.y0; xh = w.x1; yh = w.y1;
      } else {
        xl = w.x1; yl = w.y1; xh = w.x0; yh = w.y0;
      }
      float span = xh - xl;
      if (span < 1e-6f) {
        continue;
      }
      if (xl < g->a0 - EPS) {
        float t = (g->a0 - xl) / span;
        float yy = yl + (yh - yl) * t;
        seg_push(tmp, &m, out_cap,
                 (WallSeg){ xl, yl, g->a0, yy, w.inward });
      }
      if (xh > g->a1 + EPS) {
        float t = (g->a1 - xl) / span;
        float yy = yl + (yh - yl) * t;
        seg_push(tmp, &m, out_cap,
                 (WallSeg){ g->a1, yy, xh, yh, w.inward });
      }
    } else {
      if (adx > ady + 1e-4f) {
        seg_push(tmp, &m, out_cap, w);
        continue;
      }
      if (fabsf(w.x0 - g->pos) > GAP_WALL_TOL ||
          fabsf(w.x1 - g->pos) > GAP_WALL_TOL) {
        seg_push(tmp, &m, out_cap, w);
        continue;
      }
      float lo = ir_minf(w.y0, w.y1);
      float hi = ir_maxf(w.y0, w.y1);
      if (hi <= g->a0 + EPS || lo >= g->a1 - EPS) {
        seg_push(tmp, &m, out_cap, w);
        continue;
      }
      float xl, yl, xh, yh;
      if (w.y0 <= w.y1) {
        xl = w.x0; yl = w.y0; xh = w.x1; yh = w.y1;
      } else {
        xl = w.x1; yl = w.y1; xh = w.x0; yh = w.y0;
      }
      float span = yh - yl;
      if (span < 1e-6f) {
        continue;
      }
      if (yl < g->a0 - EPS) {
        float t = (g->a0 - yl) / span;
        float xx = xl + (xh - xl) * t;
        seg_push(tmp, &m, out_cap,
                 (WallSeg){ xl, yl, xx, g->a0, w.inward });
      }
      if (yh > g->a1 + EPS) {
        float t = (g->a1 - yl) / span;
        float xx = xl + (xh - xl) * t;
        seg_push(tmp, &m, out_cap,
                 (WallSeg){ xx, g->a1, xh, yh, w.inward });
      }
    }
  }
  for (int i = 0; i < m; i++) {
    walls[i] = tmp[i];
  }
  *n = m;
}

static float point_seg_dist2(float px, float py, float ax, float ay,
                             float bx, float by) {
  float vx = bx - ax;
  float vy = by - ay;
  float len2 = vx * vx + vy * vy;
  float t = 0.0f;
  if (len2 > 1e-8f) {
    t = ir_clampf(((px - ax) * vx + (py - ay) * vy) / len2, 0.0f, 1.0f);
  }
  float cx = ax + vx * t;
  float cy = ay + vy * t;
  float dx = px - cx;
  float dy = py - cy;
  return dx * dx + dy * dy;
}

static void drop_short_walls_near_door(WallSeg *walls, int *n, int cap,
                                       const Door *d) {
  if (!d->has_gap || d->ngaps <= 0) {
    return;
  }
  WallSeg tmp[MAX_FLOOR_WALLS + 128];
  int out_cap = cap;
  if (out_cap > MAX_FLOOR_WALLS + 128) {
    out_cap = MAX_FLOOR_WALLS + 128;
  }
  int m = 0;
  float tol2 = GAP_POS_TOL * GAP_POS_TOL;
  for (int i = 0; i < *n; i++) {
    WallSeg w = walls[i];
    float dx = w.x1 - w.x0;
    float dy = w.y1 - w.y0;
    float len2 = dx * dx + dy * dy;
    bool drop = false;
    if (len2 <= 100.0f) {
      float mx = (w.x0 + w.x1) * 0.5f;
      float my = (w.y0 + w.y1) * 0.5f;
      for (int gi = 0; gi < d->ngaps; gi++) {
        const Gap *g = &d->gaps[gi];
        float ax, ay, bx, by;
        if (g->horiz) {
          ax = g->a0; ay = g->pos; bx = g->a1; by = g->pos;
        } else {
          ax = g->pos; ay = g->a0; bx = g->pos; by = g->a1;
        }
        if (point_seg_dist2(mx, my, ax, ay, bx, by) <= tol2) {
          drop = true;
          break;
        }
      }
    }
    if (!drop) {
      seg_push(tmp, &m, out_cap, w);
    }
  }
  for (int i = 0; i < m; i++) {
    walls[i] = tmp[i];
  }
  *n = m;
}

int world_build_collision(const World *w, FloorId floor, const Door *doors,
                          WallSeg *out, int max_walls) {
  int n = 0;
  int nw = 0;
  const MapWall *fw = world_floor_walls(floor, &nw);
  for (int k = 0; k < nw && n < max_walls; k++) {
    const MapWall *mw = &fw[k];
    if ((mw->flags & WALL_SOLID) == 0) {
      continue;
    }
    out[n++] = (WallSeg){ mw->x0, mw->y0, mw->x1, mw->y1, 0 };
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
  for (int i = 0; i < DOOR_COUNT; i++) {
    const Door *d = &doors[i];
    if (d->floor != floor || !d->has_gap) {
      continue;
    }
    if (d->state == DOOR_UNLOCKED) {
      for (int gi = 0; gi < d->ngaps; gi++) {
        subtract_gap_from_walls(out, &n, max_walls, &d->gaps[gi]);
      }
      drop_short_walls_near_door(out, &n, max_walls, d);
    } else {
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
  if (dx == 0.0f && dy == 0.0f) {
    if (out_moved_x) *out_moved_x = 0.0f;
    if (out_moved_y) *out_moved_y = 0.0f;
    return false;
  }
  if (world_circle_valid(w, floor, ox + dx, oy + dy, radius, walls,
                         nwalls)) {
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
