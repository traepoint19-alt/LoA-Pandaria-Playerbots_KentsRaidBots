-- Kent's server: rare mount and pet vendors, and a gold-to-Shop coin vendor.
--
-- Adds three NPCs (spawn them in game with .npc add, see the bottom of this file):
--   190100 Zhu the Collector       - rare and unavailable mounts, for gold
--   190101 Mei the Collector       - rare and unavailable battle pets, for gold
--   190102 Gizzle Coinpurse        - Pandaria-Coins for gold (use a coin and its
--                                    value goes to your account's Shop balance,
--                                    so players can buy Shop items with gold)
--
-- Prices are in copper (10000 copper = 1 gold). Change the numbers just below,
-- then run the whole file again: it is safe to run more than once.
-- Note: a vendor price is the item's BuyPrice, so the items in this file cost
-- the same at any other vendor that sells them.

SET @MOUNT_STORE   := 50000000;   --  5,000 gold: Shop mounts (Celestial Steed, Heart of the Aspects...)
SET @MOUNT_PROMO   := 50000000;   --  5,000 gold: BlizzCon, collector's edition, Recruit-a-Friend
SET @MOUNT_TCG     := 75000000;   --  7,500 gold: Trading Card Game mounts
SET @MOUNT_REMOVED := 100000000;  -- 10,000 gold: mounts removed from the game
SET @MOUNT_GLAD    := 150000000;  -- 15,000 gold: arena Gladiator mounts
SET @PET           := 10000000;   --  1,000 gold: every pet on Mei's list
SET @COIN          := 1000000;    --    100 gold per Shop coin (a 10-coin item costs 10x this)

SET @NPC_MOUNTS := 190100;
SET @NPC_PETS   := 190101;
SET @NPC_COINS  := 190102;

-- NPCs
DELETE FROM `creature_template` WHERE `entry` IN (@NPC_MOUNTS, @NPC_PETS, @NPC_COINS);
INSERT INTO `creature_template` (`entry`, `name`, `subname`, `minlevel`, `maxlevel`, `exp`, `faction`, `npcflag`, `unit_class`, `unit_flags`, `type`, `type_flags`, `ScriptName`) VALUES
(@NPC_MOUNTS, 'Zhu the Collector', 'Rare Mounts',     90, 90, 4, 35, 128, 1, 768, 7, 0, ''),
(@NPC_PETS,   'Mei the Collector', 'Rare Pets',       90, 90, 4, 35, 128, 1, 768, 7, 0, ''),
(@NPC_COINS,  'Gizzle Coinpurse',  'Shop Coins',      90, 90, 4, 35, 128, 1, 768, 7, 0, '');

DELETE FROM `creature_template_model` WHERE `CreatureID` IN (@NPC_MOUNTS, @NPC_PETS, @NPC_COINS);
INSERT INTO `creature_template_model` (`CreatureID`, `Idx`, `CreatureDisplayID`, `DisplayScale`, `Probability`, `VerifiedBuild`) VALUES
(@NPC_MOUNTS, 0, 44273, 1, 1, 18414),  -- pandaren (Jaluu the Generous)
(@NPC_PETS,   0, 44182, 1, 1, 18414),  -- pandaren (Sage Whiteheart)
(@NPC_COINS,  0, 26464, 1, 1, 18414);  -- goblin (Xazi Smolderpipe)

DELETE FROM `creature_template_addon` WHERE `entry` IN (@NPC_MOUNTS, @NPC_PETS, @NPC_COINS);
INSERT INTO `creature_template_addon` (`entry`, `SheathState`) VALUES
(@NPC_MOUNTS, 1), (@NPC_PETS, 1), (@NPC_COINS, 1);

DELETE FROM `npc_vendor` WHERE `entry` IN (@NPC_MOUNTS, @NPC_PETS, @NPC_COINS);

-- Zhu the Collector: mounts
INSERT INTO `npc_vendor` (`entry`, `slot`, `item`, `maxcount`, `incrtime`, `ExtendedCost`, `type`) VALUES
(@NPC_MOUNTS, 0, 54811, 0, 0, 0, 1), -- Celestial Steed
(@NPC_MOUNTS, 1, 69846, 0, 0, 0, 1), -- Winged Guardian
(@NPC_MOUNTS, 2, 78924, 0, 0, 0, 1), -- Heart of the Aspects
(@NPC_MOUNTS, 3, 107951, 0, 0, 0, 1), -- Iron Skyreaver
(@NPC_MOUNTS, 4, 97989, 0, 0, 0, 1), -- Enchanted Fey Dragon
(@NPC_MOUNTS, 5, 112327, 0, 0, 0, 1), -- Grinning Reaver
(@NPC_MOUNTS, 6, 95341, 0, 0, 0, 1), -- Armored Bloodwing
(@NPC_MOUNTS, 7, 92724, 0, 0, 0, 1), -- Swift Windsteed
(@NPC_MOUNTS, 8, 98618, 0, 0, 0, 1), -- Hearthsteed
(@NPC_MOUNTS, 9, 109013, 0, 0, 0, 1), -- Reins of the Dread Raven
(@NPC_MOUNTS, 10, 43599, 0, 0, 0, 1), -- Big Blizzard Bear
(@NPC_MOUNTS, 11, 76755, 0, 0, 0, 1), -- Tyrael's Charger
(@NPC_MOUNTS, 12, 85870, 0, 0, 0, 1), -- Imperial Quilen
(@NPC_MOUNTS, 13, 76889, 0, 0, 0, 1), -- Spectral Gryphon
(@NPC_MOUNTS, 14, 76902, 0, 0, 0, 1), -- Spectral Wind Rider
(@NPC_MOUNTS, 15, 73838, 0, 0, 0, 1), -- Mountain Horse
(@NPC_MOUNTS, 16, 73839, 0, 0, 0, 1), -- Swift Mountain Horse
(@NPC_MOUNTS, 17, 49283, 0, 0, 0, 1), -- Reins of the Spectral Tiger
(@NPC_MOUNTS, 18, 49284, 0, 0, 0, 1), -- Reins of the Swift Spectral Tiger
(@NPC_MOUNTS, 19, 46778, 0, 0, 0, 1), -- Magic Rooster Egg
(@NPC_MOUNTS, 20, 49285, 0, 0, 0, 1), -- X-51 Nether-Rocket
(@NPC_MOUNTS, 21, 49286, 0, 0, 0, 1), -- X-51 Nether-Rocket X-TREME
(@NPC_MOUNTS, 22, 49282, 0, 0, 0, 1), -- Big Battle Bear
(@NPC_MOUNTS, 23, 54068, 0, 0, 0, 1), -- Wooly White Rhino
(@NPC_MOUNTS, 24, 69228, 0, 0, 0, 1), -- Savage Raptor
(@NPC_MOUNTS, 25, 79771, 0, 0, 0, 1), -- Feldrake
(@NPC_MOUNTS, 26, 68825, 0, 0, 0, 1), -- Amani Dragonhawk
(@NPC_MOUNTS, 27, 72582, 0, 0, 0, 1), -- Corrupted Hippogryph
(@NPC_MOUNTS, 28, 23720, 0, 0, 0, 1), -- Riding Turtle
(@NPC_MOUNTS, 29, 19902, 0, 0, 0, 1), -- Swift Zulian Tiger
(@NPC_MOUNTS, 30, 19872, 0, 0, 0, 1), -- Swift Razzashi Raptor
(@NPC_MOUNTS, 31, 21176, 0, 0, 0, 1), -- Black Qiraji Resonating Crystal
(@NPC_MOUNTS, 32, 33809, 0, 0, 0, 1), -- Amani War Bear
(@NPC_MOUNTS, 33, 69747, 0, 0, 0, 1), -- Amani Battle Bear
(@NPC_MOUNTS, 34, 68824, 0, 0, 0, 1), -- Swift Zulian Panther
(@NPC_MOUNTS, 35, 68823, 0, 0, 0, 1), -- Armored Razzashi Raptor
(@NPC_MOUNTS, 36, 44164, 0, 0, 0, 1), -- Reins of the Black Proto-Drake
(@NPC_MOUNTS, 37, 44175, 0, 0, 0, 1), -- Reins of the Plagued Proto-Drake
(@NPC_MOUNTS, 38, 44160, 0, 0, 0, 1), -- Reins of the Red Proto-Drake
(@NPC_MOUNTS, 39, 45802, 0, 0, 0, 1), -- Reins of the Rusted Proto-Drake
(@NPC_MOUNTS, 40, 45801, 0, 0, 0, 1), -- Reins of the Ironbound Proto-Drake
(@NPC_MOUNTS, 41, 51954, 0, 0, 0, 1), -- Reins of the Bloodbathed Frostbrood Vanquisher
(@NPC_MOUNTS, 42, 51955, 0, 0, 0, 1), -- Reins of the Icebound Frostbrood Vanquisher
(@NPC_MOUNTS, 43, 62900, 0, 0, 0, 1), -- Reins of the Volcanic Stone Drake
(@NPC_MOUNTS, 44, 62901, 0, 0, 0, 1), -- Reins of the Drake of the East Wind
(@NPC_MOUNTS, 45, 77068, 0, 0, 0, 1), -- Reins of the Twilight Harbinger
(@NPC_MOUNTS, 46, 69230, 0, 0, 0, 1), -- Corrupted Egg of Millagazor
(@NPC_MOUNTS, 47, 30609, 0, 0, 0, 1), -- Swift Nether Drake
(@NPC_MOUNTS, 48, 34092, 0, 0, 0, 1), -- Merciless Nether Drake
(@NPC_MOUNTS, 49, 37676, 0, 0, 0, 1), -- Vengeful Nether Drake
(@NPC_MOUNTS, 50, 43516, 0, 0, 0, 1), -- Brutal Nether Drake
(@NPC_MOUNTS, 51, 46708, 0, 0, 0, 1), -- Deadly Gladiator's Frost Wyrm
(@NPC_MOUNTS, 52, 46171, 0, 0, 0, 1), -- Furious Gladiator's Frost Wyrm
(@NPC_MOUNTS, 53, 47840, 0, 0, 0, 1), -- Relentless Gladiator's Frost Wyrm
(@NPC_MOUNTS, 54, 50435, 0, 0, 0, 1), -- Wrathful Gladiator's Frost Wyrm
(@NPC_MOUNTS, 55, 71339, 0, 0, 0, 1), -- Vicious Gladiator's Twilight Drake
(@NPC_MOUNTS, 56, 71954, 0, 0, 0, 1), -- Ruthless Gladiator's Twilight Drake
(@NPC_MOUNTS, 57, 85785, 0, 0, 0, 1), -- Cataclysmic Gladiator's Twilight Drake
(@NPC_MOUNTS, 58, 95041, 0, 0, 0, 1), -- Malevolent Gladiator's Cloud Serpent
(@NPC_MOUNTS, 59, 104325, 0, 0, 0, 1), -- Tyrannical Gladiator's Cloud Serpent
(@NPC_MOUNTS, 60, 104326, 0, 0, 0, 1), -- Grievous Gladiator's Cloud Serpent
(@NPC_MOUNTS, 61, 104327, 0, 0, 0, 1); -- Prideful Gladiator's Cloud Serpent

-- Mei the Collector: pets
INSERT INTO `npc_vendor` (`entry`, `slot`, `item`, `maxcount`, `incrtime`, `ExtendedCost`, `type`) VALUES
(@NPC_PETS, 0, 13583, 0, 0, 0, 1), -- Panda Collar
(@NPC_PETS, 1, 13584, 0, 0, 0, 1), -- Diablo Stone
(@NPC_PETS, 2, 13582, 0, 0, 0, 1), -- Zergling Leash
(@NPC_PETS, 3, 20371, 0, 0, 0, 1), -- Blue Murloc Egg
(@NPC_PETS, 4, 30360, 0, 0, 0, 1), -- Lurky's Egg
(@NPC_PETS, 5, 45180, 0, 0, 0, 1), -- Murkimus' Little Spear
(@NPC_PETS, 6, 22114, 0, 0, 0, 1), -- Pink Murloc Egg
(@NPC_PETS, 7, 46802, 0, 0, 0, 1), -- Heavy Murloc Egg
(@NPC_PETS, 8, 20651, 0, 0, 0, 1), -- Orange Murloc Egg
(@NPC_PETS, 9, 22780, 0, 0, 0, 1), -- White Murloc Egg
(@NPC_PETS, 10, 67418, 0, 0, 0, 1), -- Smoldering Murloc Egg
(@NPC_PETS, 11, 106244, 0, 0, 0, 1), -- Murkalot's Flail
(@NPC_PETS, 12, 71726, 0, 0, 0, 1), -- Murky's Little Soulstone
(@NPC_PETS, 13, 34518, 0, 0, 0, 1), -- Golden Pig Coin
(@NPC_PETS, 14, 34519, 0, 0, 0, 1), -- Silver Pig Coin
(@NPC_PETS, 15, 32588, 0, 0, 0, 1), -- Banana Charm
(@NPC_PETS, 16, 34492, 0, 0, 0, 1), -- Rocket Chicken
(@NPC_PETS, 17, 34493, 0, 0, 0, 1), -- Dragon Kite
(@NPC_PETS, 18, 23713, 0, 0, 0, 1), -- Hippogryph Hatchling
(@NPC_PETS, 19, 25535, 0, 0, 0, 1), -- Netherwhelp's Collar
(@NPC_PETS, 20, 39286, 0, 0, 0, 1), -- Frosty's Collar
(@NPC_PETS, 21, 41133, 0, 0, 0, 1), -- Unhatched Mr. Chilly
(@NPC_PETS, 22, 49693, 0, 0, 0, 1), -- Lil' Phylactery
(@NPC_PETS, 23, 49665, 0, 0, 0, 1), -- Pandaren Monk
(@NPC_PETS, 24, 54847, 0, 0, 0, 1), -- Lil' XT
(@NPC_PETS, 25, 68385, 0, 0, 0, 1), -- Lil' Ragnaros
(@NPC_PETS, 26, 62540, 0, 0, 0, 1), -- Lil' Deathwing
(@NPC_PETS, 27, 56806, 0, 0, 0, 1), -- Mini Thor
(@NPC_PETS, 28, 93669, 0, 0, 0, 1), -- Gusting Grimoire
(@NPC_PETS, 29, 70099, 0, 0, 0, 1), -- Cenarion Hatchling
(@NPC_PETS, 30, 68618, 0, 0, 0, 1), -- Moonkin Hatchling
(@NPC_PETS, 31, 72068, 0, 0, 0, 1), -- Guardian Cub
(@NPC_PETS, 32, 37297, 0, 0, 0, 1), -- Gold Medallion
(@NPC_PETS, 33, 37298, 0, 0, 0, 1), -- Competitor's Souvenir
(@NPC_PETS, 34, 39656, 0, 0, 0, 1), -- Tyrael's Hilt
(@NPC_PETS, 35, 76062, 0, 0, 0, 1), -- Fetish Shaman's Spear
(@NPC_PETS, 36, 49646, 0, 0, 0, 1), -- Core Hound Pup
(@NPC_PETS, 37, 85871, 0, 0, 0, 1), -- Lucky Quilen Cub
(@NPC_PETS, 38, 68841, 0, 0, 0, 1), -- Nightsaber Cub
(@NPC_PETS, 39, 49663, 0, 0, 0, 1), -- Wind Rider Cub
(@NPC_PETS, 40, 49662, 0, 0, 0, 1), -- Gryphon Hatchling
(@NPC_PETS, 41, 71624, 0, 0, 0, 1), -- Purple Puffer
(@NPC_PETS, 42, 22781, 0, 0, 0, 1), -- Polar Bear Collar
(@NPC_PETS, 43, 106240, 0, 0, 0, 1), -- Alterac Brandy
(@NPC_PETS, 44, 98550, 0, 0, 0, 1), -- Blossoming Ancient
(@NPC_PETS, 45, 78916, 0, 0, 0, 1), -- Soul of the Aspects
(@NPC_PETS, 46, 106256, 0, 0, 0, 1), -- Treasure Goblin's Pack
(@NPC_PETS, 47, 109014, 0, 0, 0, 1), -- Dread Hatchling
(@NPC_PETS, 48, 32498, 0, 0, 0, 1), -- Fortune Coin
(@NPC_PETS, 49, 90177, 0, 0, 0, 1), -- Baneling
(@NPC_PETS, 50, 49362, 0, 0, 0, 1), -- Onyxian Whelpling
(@NPC_PETS, 51, 33993, 0, 0, 0, 1), -- Mojo
(@NPC_PETS, 52, 49343, 0, 0, 0, 1), -- Spectral Tiger Cub
(@NPC_PETS, 53, 38050, 0, 0, 0, 1), -- Soul-Trader Beacon
(@NPC_PETS, 54, 49287, 0, 0, 0, 1), -- Tuskarr Kite
(@NPC_PETS, 55, 68840, 0, 0, 0, 1), -- Landro's Lichling
(@NPC_PETS, 56, 67128, 0, 0, 0, 1), -- Landro's Lil' XT
(@NPC_PETS, 57, 97549, 0, 0, 0, 1), -- Instant Arcane Sanctum Security Kit
(@NPC_PETS, 58, 90953, 0, 0, 0, 1); -- Spectral Cub

-- Gizzle Coinpurse: Shop coins
INSERT INTO `npc_vendor` (`entry`, `slot`, `item`, `maxcount`, `incrtime`, `ExtendedCost`, `type`) VALUES
(@NPC_COINS, 0, 110001, 0, 0, 0, 1), -- Pandaria-Coins 01
(@NPC_COINS, 1, 110002, 0, 0, 0, 1), -- Pandaria-Coins 02
(@NPC_COINS, 2, 110003, 0, 0, 0, 1), -- Pandaria-Coins 05
(@NPC_COINS, 3, 110004, 0, 0, 0, 1); -- Pandaria-Coins 10

-- Prices
UPDATE `item_template` SET `BuyPrice` = @MOUNT_STORE WHERE `entry` IN (54811, 69846, 78924, 107951, 97989, 112327, 95341, 92724, 98618, 109013);
UPDATE `item_template` SET `BuyPrice` = @MOUNT_PROMO WHERE `entry` IN (43599, 76755, 85870, 76889, 76902, 73838, 73839);
UPDATE `item_template` SET `BuyPrice` = @MOUNT_TCG WHERE `entry` IN (49283, 49284, 46778, 49285, 49286, 49282, 54068, 69228, 79771, 68825, 72582, 23720);
UPDATE `item_template` SET `BuyPrice` = @MOUNT_REMOVED WHERE `entry` IN (19902, 19872, 21176, 33809, 69747, 68824, 68823, 44164, 44175, 44160, 45802, 45801, 51954, 51955, 62900, 62901, 77068, 69230);
UPDATE `item_template` SET `BuyPrice` = @MOUNT_GLAD WHERE `entry` IN (30609, 34092, 37676, 43516, 46708, 46171, 47840, 50435, 71339, 71954, 85785, 95041, 104325, 104326, 104327);
UPDATE `item_template` SET `BuyPrice` = @PET WHERE `entry` IN (13583, 13584, 13582, 20371, 30360, 45180, 22114, 46802, 20651, 22780, 67418, 106244, 71726, 34518, 34519, 32588, 34492, 34493, 23713, 25535, 39286, 41133, 49693, 49665, 54847, 68385, 62540, 56806, 93669, 70099, 68618, 72068, 37297, 37298, 39656, 76062, 49646, 85871, 68841, 49663, 49662, 71624, 22781, 106240, 98550, 78916, 106256, 109014, 32498, 90177, 49362, 33993, 49343, 38050, 49287, 68840, 67128, 97549, 90953);
UPDATE `item_template` SET `BuyPrice` = @COIN * 1  WHERE `entry` = 110001;
UPDATE `item_template` SET `BuyPrice` = @COIN * 2  WHERE `entry` = 110002;
UPDATE `item_template` SET `BuyPrice` = @COIN * 5  WHERE `entry` = 110003;
UPDATE `item_template` SET `BuyPrice` = @COIN * 10 WHERE `entry` = 110004;

-- To place the NPCs: log in as a GM, stand where you want each one, and type
--   .npc add 190100     (mounts)
--   .npc add 190101     (pets)
--   .npc add 190102     (Shop coins)
-- They are saved and come back after a restart.
