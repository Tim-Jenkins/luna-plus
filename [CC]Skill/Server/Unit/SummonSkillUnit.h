#pragma once

#include "SkillUnit.h"

class cSummonSkillUnit :
	public cSkillUnit
{
public:
	cSummonSkillUnit(cActiveSkillObject&);
	virtual ~cSummonSkillUnit(void);
	virtual BOOL Excute();
};