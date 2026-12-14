#pragma once
#include "SkillUnit.h"

class cSpecialSkillUnit :
	public cSkillUnit
{
public:
	cSpecialSkillUnit(cActiveSkillObject&);
	virtual ~cSpecialSkillUnit();
	virtual BOOL Excute();
};
