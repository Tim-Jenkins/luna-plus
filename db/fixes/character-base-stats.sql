-- Gives characters created without CharacterBaseStatus.bin their base stats (#46).
--
-- Until data/minimal had that file, the Agent created every character with 0 in every stat.
-- This adds the race and class base values (the same as CharacterBaseStatus.bin) to the
-- character's current stats, so any level-up points already spent are kept.
--
-- A correctly created character has at least 265 stat points (every base set adds up to 265),
-- so only characters below that are changed, and running the script again changes nothing.

USE [LUNA_GAMEDB]
GO

UPDATE c
SET		CHARACTER_STR	= c.CHARACTER_STR + b.str
	,	CHARACTER_DEX	= c.CHARACTER_DEX + b.dex
	,	CHARACTER_VIT	= c.CHARACTER_VIT + b.vit
	,	CHARACTER_INT	= c.CHARACTER_INT + b.int
	,	CHARACTER_WIS	= c.CHARACTER_WIS + b.wis
OUTPUT	inserted.CHARACTER_IDX, inserted.CHARACTER_NAME
	,	inserted.CHARACTER_STR, inserted.CHARACTER_DEX, inserted.CHARACTER_VIT
	,	inserted.CHARACTER_INT, inserted.CHARACTER_WIS
FROM	TB_CHARACTER c
JOIN	(VALUES
		-- race (CHARACTER_STAGE): 0 human, 1 elf, 2 devil
		-- class (CHARACTER_JOB1): 1 fighter, 2 rogue, 3 mage, 4 devil
			(0, 1, 80, 50, 70, 30, 35)
		,	(0, 2, 60, 70, 60, 35, 40)
		,	(0, 3, 40, 35, 55, 65, 70)
		,	(1, 1, 65, 60, 65, 35, 40)
		,	(1, 2, 55, 75, 55, 40, 40)
		,	(1, 3, 35, 40, 45, 70, 75)
		,	(2, 4, 60, 40, 45, 60, 60)
		) AS b (race, job, str, dex, vit, int, wis)
	ON	b.race = c.CHARACTER_STAGE
	AND	b.job = c.CHARACTER_JOB1
WHERE	c.CHARACTER_STR + c.CHARACTER_DEX + c.CHARACTER_VIT + c.CHARACTER_INT + c.CHARACTER_WIS < 265
GO
