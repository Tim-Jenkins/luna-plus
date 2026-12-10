-- Stored procedures the servers call that are missing from LUNA_GAMEDB.sql,
-- written from their call sites. Run after LUNA_GAMEDB.sql; safe to re-run.
-- See db/README.md for which are real implementations and which are no-ops.
USE [LUNA_GAMEDB]
GO
SET ANSI_NULLS ON
GO
SET QUOTED_IDENTIFIER ON
GO

-- The exported MP_GAMEROOM_UPDATE_POINT is missing a GO, so its body ends with
-- "DROP PROCEDURE MP_GAMEROOM_LOAD_POINT" and every call would drop that
-- procedure. Same procedure without the tail.
CREATE OR ALTER PROCEDURE [dbo].[MP_GAMEROOM_UPDATE_POINT]
(
	@CharIdx int,
	@Point int
)
AS
BEGIN
	SET NOCOUNT ON

	DECLARE @UserIdx int
	SELECT @UserIdx = USER_IDX FROM TB_CHARACTER WHERE CHARACTER_IDX = @CharIdx
	IF @@ROWCOUNT = 0
		RETURN

	UPDATE TB_GAMEROOM SET PCROOM_POINT = @Point WHERE USER_IDX = @UserIdx
END
GO

-- [Server]Map/Player.cpp: PC room state when a player in a PC room logs in.
-- RLoadPCRoomPoint reads: point, can receive today's items, PC room members
-- online, buff provided, buff day, user index.
CREATE OR ALTER PROCEDURE [dbo].[MP_GAMEROOM_LOAD_POINT]
(
	@CharIdx int,
	@PCRoomIdx int,
	@MapNum int
)
AS
BEGIN
	SET NOCOUNT ON

	DECLARE @UserIdx int
	SELECT @UserIdx = USER_IDX FROM TB_CHARACTER WHERE CHARACTER_IDX = @CharIdx
	IF @@ROWCOUNT = 0
		RETURN

	IF NOT EXISTS (SELECT NULL FROM TB_GAMEROOM WHERE USER_IDX = @UserIdx)
		INSERT TB_GAMEROOM (USER_IDX) VALUES (@UserIdx)

	UPDATE TB_GAMEROOM
	SET PCROOM_INDEX = @PCRoomIdx, CHARACTER_IDX = @CharIdx, LOGIN_MAP = @MapNum
	WHERE USER_IDX = @UserIdx

	-- Items are handed out once a day, resetting at 06:00, as in MP_GAMEROOM_PROVIDE_ITEM.
	SELECT
		G.PCROOM_POINT,
		CASE WHEN DATEDIFF(DAY, DATEADD(HOUR, -6, G.PROVIDE_TIME), GETDATE()) >= 1 THEN 1 ELSE 0 END,
		(SELECT COUNT(*) FROM TB_GAMEROOM WHERE PCROOM_INDEX = @PCRoomIdx AND CHARACTER_IDX <> 0),
		G.PROVIDE_BUFF,
		G.BUFF_DAY,
		G.USER_IDX
	FROM TB_GAMEROOM G
	WHERE G.USER_IDX = @UserIdx
END
GO

-- [Server]Map/MapDBMsgParser.cpp GuildMarkDelete. RGuildMarkDelete reads
-- guild index (0 = nothing deleted), mark index, character index.
CREATE OR ALTER PROCEDURE [dbo].[MP_GUILD_MARKDELETE]
(
	@GuildIdx int,
	@CharacterIdx int
)
AS
BEGIN
	SET NOCOUNT ON
	SET XACT_ABORT ON

	DECLARE @MarkIdx int
	SELECT @MarkIdx = MarkName FROM TB_GUILD WHERE GuildIdx = @GuildIdx

	IF ISNULL(@MarkIdx, 0) = 0
	BEGIN
		SELECT 0, 0, @CharacterIdx
		RETURN
	END

	BEGIN TRAN
		DELETE TB_GUILDMARK WHERE GuildIdx = @GuildIdx
		UPDATE TB_GUILD SET MarkName = 0 WHERE GuildIdx = @GuildIdx
		UPDATE TB_CHARACTER SET CHARACTER_MUNPAMARKIDX = 0 WHERE CHARACTER_MUNPAIDX = @GuildIdx
	COMMIT

	SELECT @GuildIdx, @MarkIdx, @CharacterIdx
END
GO

-- [Server]Agent/AgentDBMsgParser.cpp Family_DeleteEmblem. No result is read.
CREATE OR ALTER PROCEDURE [dbo].[MP_FAMILY_DELETE_EMBLEM]
(
	@FamilyID int
)
AS
BEGIN
	SET NOCOUNT ON
	DELETE TB_FAMILY_EMBLEM WHERE [ID] = @FamilyID
END
GO

-- [Server]Map/MapDBMsgParser.cpp PetInfoRemove (currently has no callers).
-- Removes the pet and the fixed-skill items MP_PET_INFO_ADD gave it.
CREATE OR ALTER PROCEDURE [dbo].[MP_PET_INFO_REMOVE]
(
	@ItemDBIdx int
)
AS
BEGIN
	SET NOCOUNT ON
	SET XACT_ABORT ON

	DECLARE @PetIdx int
	SELECT @PetIdx = PET_IDX FROM TB_PET WHERE ITEM_DBIDX = @ItemDBIdx
	IF @PetIdx IS NULL
		RETURN

	BEGIN TRAN
		DELETE TB_ITEM WHERE PET_IDX = @PetIdx
		DELETE TB_PET WHERE PET_IDX = @PetIdx
	COMMIT
END
GO

-- [Server]Map/MapDBMsgParser.cpp UpdateSkillExpByTime (currently has no
-- callers). TB_SKILL has no experience column, so there is nothing to store.
CREATE OR ALTER PROCEDURE [dbo].[MP_SKILLTREE_UPDATEEXPBYTIME]
(
	@CharIdx int,
	@SkillDBIdx int,
	@Exp float
)
AS
	SET NOCOUNT ON
GO

-- [Server]Map/MapDBMsgParser.cpp GTRewardMoneyInsert: guild tournament prize
-- money for the guild master. RGTRewardMoneyInsert reads character index and
-- amount, then the Map server adds the money to the player if they're online.
-- Adding it here too keeps it for a master who is offline. An online player's
-- next save writes their in-memory total, which already includes it.
CREATE OR ALTER PROCEDURE [dbo].[MP_GT_REWARD_MONEY]
(
	@CharIdx int,
	@Money bigint
)
AS
BEGIN
	SET NOCOUNT ON

	-- The server formats a DWORD with %d, so amounts over 2^31 arrive negative.
	IF @Money < 0
		SET @Money = @Money + 4294967296

	-- MONEYTYPE is a DWORD.
	UPDATE TB_CHARACTER
	SET CHARACTER_MONEY = CASE WHEN CHARACTER_MONEY + @Money > 4294967295 THEN 4294967295
		ELSE CHARACTER_MONEY + @Money END
	WHERE CHARACTER_IDX = @CharIdx

	IF @@ROWCOUNT = 0
		RETURN

	SELECT @CharIdx, @Money
END
GO

-- [Server]Agent/AgentDBMsgParser.cpp GM_UpdateUserState (currently has no
-- callers): block or unblock the account that owns a character. Like
-- MP_GMTOOL_UpdateUserLevel in LUNA_MEMBERDB, it sets the account's sta_num.
-- RGM_UpdateUserState reads the number of accounts changed (0 = failed).
CREATE OR ALTER PROCEDURE [dbo].[MP_GMTOOL_UPDATEUSERSTATE]
(
	@ServerGroup int,
	@CharName varchar(16),
	@UserState int
)
AS
BEGIN
	SET NOCOUNT ON

	UPDATE M
	SET sta_num = @UserState
	FROM [LUNA_MEMBERDB].[dbo].[chr_log_info] M
	INNER JOIN TB_CHARACTER C ON C.USER_IDX = M.propid
	WHERE C.CHARACTER_NAME = @CharName

	SELECT @@ROWCOUNT
END
GO

-- [Server]Map/MapDBMsgParser.cpp and [Server]Agent/AgentDBMsgParser.cpp
-- WebEvent: told the operator's web event system about milestones (level ups
-- and so on). There's no such system, so this is a no-op.
CREATE OR ALTER PROCEDURE [dbo].[MP_WEB_EVENT]
(
	@UserIdx int,
	@Type varchar(10)
)
AS
	SET NOCOUNT ON
GO

-- [Server]Map/ItemManager.cpp: after a stack is split, the new stack keeps the
-- original's seal state and remaining time (the server copies nRemainSecond in
-- memory too). No result is read.
CREATE OR ALTER PROCEDURE [dbo].[MP_ITEM_DIVIDE_UNSEALED]
(
	@OriginalDBIdx int,
	@DividedDBIdx int
)
AS
BEGIN
	SET NOCOUNT ON

	UPDATE D
	SET ITEM_SEAL = O.ITEM_SEAL,
		ITEM_ENDTIME = O.ITEM_ENDTIME,
		ITEM_REMAINTIME = O.ITEM_REMAINTIME
	FROM TB_ITEM D
	INNER JOIN TB_ITEM O ON O.ITEM_DBIDX = @OriginalDBIdx
	WHERE D.ITEM_DBIDX = @DividedDBIdx
END
GO

-- [Server]Map/trigger/Trigger.cpp CTrigger::SaveToDb: saves a trigger's
-- repeat count, which MP_TRIGGER_SELECT and MP_TRIGGER_SELECT_COUNT read back.
-- No result is read.
CREATE OR ALTER PROCEDURE [dbo].[MP_TRIGGER_UPDATE]
(
	@ScriptIdx bigint,
	@Name varchar(64),
	@OwnerType int,
	@OwnerIdx int,
	@RepeatCount int,
	@MapIdx int
)
AS
BEGIN
	SET NOCOUNT ON

	UPDATE TB_TRIGGER
	SET NAME = LEFT(@Name, 30), REPEAT_COUNT = @RepeatCount, REG_DATE = GETDATE()
	WHERE SCRIPT_IDX = @ScriptIdx AND OWNER_TYPE = @OwnerType
		AND OWNER_IDX = @OwnerIdx AND MAP_IDX = @MapIdx

	IF @@ROWCOUNT = 0
		INSERT TB_TRIGGER (SCRIPT_IDX, NAME, OWNER_TYPE, OWNER_IDX, REPEAT_COUNT, MAP_IDX)
		VALUES (@ScriptIdx, LEFT(@Name, 30), @OwnerType, @OwnerIdx, @RepeatCount, @MapIdx)
END
GO

-- New characters start on map 19, The Gate of Alker (login point 2018), next to Rien
-- (CreateCharacter in [Server]Agent/AgentDBMsgParser.cpp). The exported procedure
-- always gives them Alker Harbor's position (45500, 36100) on map 20, which on map 19
-- is the wrong place. Same procedure, with the start position taken from the login point.
CREATE OR ALTER PROCEDURE [dbo].[MP_CHARACTER_CreateCharacter]
(
	@USER_IDX				int
,	@CHARACTER_Strength		smallint
,	@CHARACTER_Dexterity	smallint
,	@CHARACTER_Vitality		smallint
,	@CHARACTER_Intelligence	smallint
,	@CHARACTER_Wisdom		smallint
,	@CHARACTER_NAME			varchar(16)
,	@CHARACTER_FACETYPE		tinyint
,	@CHARACTER_HEADTYPE		tinyint
,	@CHARACTER_MAP			tinyint
,	@CHARACTER_GENDER		tinyint
,	@CHARACTER_RACE			tinyint
,	@CHARACTER_JOB			smallint
, 	@CHARACTER_LOGINPOINT	int
,	@ServerNo				int
,	@IP						varchar(16)
,	@CHARACTER_WEAPON		int
,	@CHARACTER_DRESS		int
)
as
	Set Nocount on

	declare @presentKind tinyint
	declare @presentItem int

-- ?瑞 ?? 陛棟 議葛攪 熱 薯?
if((select count(*) from TB_CHARACTER where USER_IDX = @USER_IDX and character_birth > getdate() - 1) >= 5)
	begin
		select 1			-- 議葛攪陛 粕獺? 葬?
		return
	end


if((select count(*) from TB_CHARACTER where USER_IDX = @USER_IDX and CHARACTER_STANDINDEX != 5) > 4)
begin
	select 1			-- 議葛攪陛 粕獺? 葬?
	return
end

if exists ( select * from TB_CHARACTER where CHARACTER_NAME = @CHARACTER_NAME )
begin
	select 2
	return 	-- 議葛檜?檜 ??脾 葬?
end
/*
declare @StandIndex int
set @StandIndex = 1 + 
(
select top 1 character_standindex
from tb_character
where user_idx = @USER_IDX and character_standindex < 5
order by character_standindex desc
)
if @StandIndex is NULL
begin
	set @StandIndex = 0
end
*/
declare @StandIndex int
declare @n		int
select @StandIndex = count(character_idx) from tb_character where user_idx = @USER_IDX
set @n = 0
if(@StandIndex != 0) 
begin
	while(@n < 5)
	begin 
		if exists (select * from tb_character where character_standindex = @n and user_idx = @USER_IDX)
		begin
			Set @n = @n + 1
			continue
		end
		else
		begin
			Set @StandIndex = @n
			break
		end
	end
end
--- 090703 ONS ?褶 ?陛衛 ??腎朝 等檜攪 摹樹 ? 蟾晦?
DECLARE	@CHARACTER_MAXGRADE		smallint
DECLARE	@CHARACTER_LEVELUPPOINT	smallint
DECLARE	@CHARACTER_SKILLPOINT	smallint
DECLARE	@CHARACTER_POS_X		int
DECLARE	@CHARACTER_POS_Y		int
SET		@CHARACTER_MAXGRADE		= 1
SET		@CHARACTER_LEVELUPPOINT	= 0
SET		@CHARACTER_SKILLPOINT	= 0
SET		@CHARACTER_POS_X		= 45500
SET		@CHARACTER_POS_Y		= 36100
-- The Agent sends the login point new characters start at. The export always used
-- Alker Harbor's position (map 20); start at The Gate of Alker's instead when asked.
IF @CHARACTER_LOGINPOINT = 2018
	BEGIN
		SET	@CHARACTER_POS_X		= 14700
		SET	@CHARACTER_POS_Y		= 11900
	END

-- ?褶? ?辦
IF 2 = @CHARACTER_RACE 
	BEGIN
		SET	@CHARACTER_DRESS		= 12009347
		SET	@CHARACTER_MAXGRADE		= 40	
		SET	@CHARACTER_LEVELUPPOINT	= 195
		SET	@CHARACTER_SKILLPOINT	= 918
		SET	@CHARACTER_MAP			= 96
		SET	@CHARACTER_LOGINPOINT	= 2019
		SET	@CHARACTER_POS_X		= 14500
		SET	@CHARACTER_POS_Y		= 11800
	END

insert TB_CHARACTER
(
	USER_IDX
,	CHARACTER_STANDINDEX
,	CHARACTER_STR
,	CHARACTER_DEX		
,	CHARACTER_VIT		
,	CHARACTER_INT
,	CHARACTER_WIS
,	CHARACTER_NAME	
,	CHARACTER_FACETYPE	
,	CHARACTER_HEADTYPE	
,	CHARACTER_MAP
,	CHARACTER_GENDER
,	CHARACTER_STAGE
,	CHARACTER_JOB
,	CHARACTER_JOB1
,	CHARACTER_JOB2
,	CHARACTER_JOB3
,	CHARACTER_JOB4
,	CHARACTER_JOB5
,	CHARACTER_JOB6
,	character_loginpoint
, 	character_Money	
,	character_dress
, 	CHARACTER_GRADE
,	CHARACTER_MAXGRADE
,	CHARACTER_GRADEUPPOINT
,	CHARACTER_SKILLPOINT
,	CHARACTER_POS_X
,	CHARACTER_POS_Y
)
	values
	(
		@USER_IDX
	,	@StandIndex
	,	@CHARACTER_Strength
	,	@CHARACTER_Dexterity
	,	@CHARACTER_Vitality
	,	@CHARACTER_Intelligence
	,	@CHARACTER_Wisdom
	,	@CHARACTER_NAME		
	,	@CHARACTER_FACETYPE	
	,	@CHARACTER_HEADTYPE	
	,	@CHARACTER_MAP
	,	@CHARACTER_GENDER
	,	@CHARACTER_RACE
	,	1
	,	@CHARACTER_JOB
	,	0
	,	0
	,	0
	,	0
	,	0
	, 	@CHARACTER_LOGINPOINT
	,	0
	,	@CHARACTER_DRESS
	, 	@CHARACTER_MAXGRADE
	,	@CHARACTER_MAXGRADE
	,	@CHARACTER_LEVELUPPOINT
	,	@CHARACTER_SKILLPOINT
	,	@CHARACTER_POS_X
	,	@CHARACTER_POS_Y
	)

declare @Character_idx int
set @Character_idx = @@identity

--select @Character_idx = max(Character_idx) from tb_character where @USER_IDX = User_idx
insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
	values(@Character_idx, @CHARACTER_DRESS, 82, 0, 0)

if @CHARACTER_JOB = 1
begin
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 11000001, 0, 0, 0)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 11000094, 1, 0, 0)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21000543, 2, 0, 1)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21000544, 3, 0, 1)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21001051, 4, 0, 1)
end
else if @CHARACTER_JOB = 2
begin
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 11000187, 0, 0, 0)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 11000218, 1, 0, 0)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21000543, 2, 0, 1)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21000544, 3, 0, 1)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21001051, 4, 0, 1)
end
else if @CHARACTER_JOB = 3
begin
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 11000249, 0, 0, 0)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21000543, 2, 0, 1)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21000544, 3, 0, 1)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21001051, 4, 0, 1)
end
else if @CHARACTER_JOB = 4
begin
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 11007554, 0, 0, 0)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21001551, 1, 0, 1)
	insert tb_item(character_idx, item_idx, item_position, item_qposition, item_durability)
		values(@Character_idx, 21001054, 2, 0, 1)
end

if @CHARACTER_RACE = 0
begin
	insert tb_skill	( CHARACTER_IDX, SKILL_IDX, SKILL_LEVEL )
		values ( @CHARACTER_IDX, 8001601, 1 )
end
else if @CHARACTER_RACE = 1
begin
	insert tb_skill	( CHARACTER_IDX, SKILL_IDX, SKILL_LEVEL )
		values ( @CHARACTER_IDX, 8001701, 1 )
end
else if @CHARACTER_RACE = 2
begin
	insert tb_skill	( CHARACTER_IDX, SKILL_IDX, SKILL_LEVEL )
		values ( @CHARACTER_IDX, 8001501, 1 )
end
	insert tb_skill	( CHARACTER_IDX, SKILL_IDX, SKILL_LEVEL )
		values ( @CHARACTER_IDX, 3204301, 1 )


-- 080614 LYW : 蝶鑒 ?檣? 薑爾? 議葛攪 ?檜??憮 ?堅, 評煎 婦葬? 衛??晦 陽僥?, 
-- 蝶鑒 ?檣? ?檜?? 議葛攪 ??? ?陛??.
insert tb_skillpoint(character_idx, skill_point, cumulative_point) 
values(@character_idx, @CHARACTER_SKILLPOINT, @CHARACTER_SKILLPOINT)

EXEC MP_QUICK_Update
	@character_idx,
	0,				-- 衛? 廓?
	4, 0, 0, 0,		-- 1廓 蝸煜
	0, 0, 0, 0,		-- 2廓 蝸煜
	0, 0, 0, 0,		-- 3廓 蝸煜
	4, 2, 2, 0,		-- 4廓 蝸煜
	4, 3, 3, 0,		-- 5廓 蝸煜
	4, 66, 66, 0,	-- 6廓 蝸煜
	0, 0, 0, 0,		-- 7廓 蝸煜
	4, 28, 28, 0,	-- 8廓 蝸煜
	4, 6, 6, 0,		-- 9廓 蝸煜
	4, 1, 1, 0		-- 10廓 蝸煜

insert TB_CharacterCreateInfo( character_idx, user_idx, character_name, flag, create_date, create_ip )
		values( @Character_idx, @USER_IDX, @CHARACTER_NAME, 1, getdate(), @IP )
select 0,	@Character_idx,		@CHARACTER_JOB, @CHARACTER_NAME, @CHARACTER_MAP

return
GO

-- Deleting a character at character select (#51). The exported procedure ends with
-- exec dssog59.MHCMember.dbo.up_Character_Delete, a member database on a linked server
-- of the original operator's. Locally there is no such server, so the call fails with
-- error 7202 and, with XACT_ABORT on, the deletion reports failure. Nothing locally keeps
-- a per-server character list in LUNA_MEMBERDB, so the call is dropped; the rest is the
-- same: the character is renamed '@<idx>' and marked deleted (standindex 5), its friends
-- and notes are removed, and TB_CharacterCreateInfo records the deletion.
-- Results: 1 in a party, 2 in a guild, 3 in a family or married, 5 has consignment
-- items, 6 has unclaimed parcel notes, 0 deleted.
CREATE OR ALTER PROCEDURE [dbo].[MP_CHARACTER_DeleteCharacter]
(
	@CHARACTER_IDX	int,
	@ServerNo		int,
	@IP				varchar(16)
)
AS
	SET NOCOUNT ON
	SET XACT_ABORT ON

IF (SELECT CHARACTER_PARTYIDX FROM TB_CHARACTER WHERE CHARACTER_IDX = @CHARACTER_IDX) > 0
BEGIN
	SELECT 1
	RETURN
END
ELSE IF (SELECT CHARACTER_MUNPAIDX FROM TB_CHARACTER WHERE CHARACTER_IDX = @CHARACTER_IDX) > 0
BEGIN
	SELECT 2
	RETURN
END
ELSE IF (SELECT FamilyID FROM TB_FAMILY_MEMBER WHERE MemberID = @CHARACTER_IDX) > 0
BEGIN
	SELECT 3
	RETURN
END
ELSE IF (SELECT PartnerID FROM TB_MARRIAGE WHERE PlayerID = @CHARACTER_IDX) > 0
BEGIN
	SELECT 3
	RETURN
END
ELSE IF (SELECT [CONSIGNMENT_IDX] FROM TB_CONSIGNMENT WHERE [CHARACTER_IDX] = @CHARACTER_IDX) > 0
BEGIN
	SELECT 5
	RETURN
END
ELSE IF (SELECT [Note_IDX] FROM TB_NOTE WHERE [Receiver_IDX] = @CHARACTER_IDX
		AND (0 < [PackageItemIdx] OR 0 < [PackageMoney])) > 0
BEGIN
	SELECT 6
	RETURN
END

DECLARE @insertname varchar(16)
SET @insertname = '@' + CONVERT(varchar(15), @CHARACTER_IDX)
UPDATE TB_CHARACTER SET CHARACTER_STANDINDEX = 5, CHARACTER_NAME = @insertname
WHERE CHARACTER_IDX = @CHARACTER_IDX

DELETE TB_FRIEND WHERE CHARACTER_IDX = @CHARACTER_IDX
DELETE TB_FRIEND WHERE FRIEND_IDX = @CHARACTER_IDX
DELETE TB_NOTE WHERE RECEIVER_IDX = @CHARACTER_IDX

UPDATE TB_CharacterCreateInfo SET flag = 2, delete_date = GETDATE(), delete_ip = @IP
WHERE CHARACTER_IDX = @CHARACTER_IDX

SELECT 0, @CHARACTER_IDX
GO
