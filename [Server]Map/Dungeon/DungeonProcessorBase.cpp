#include "StdAfx.h"
#include ".\DungeonProcessorBase.h"

CDungeonProcessorBase::CDungeonProcessorBase(void)
{
}

CDungeonProcessorBase::~CDungeonProcessorBase(void)
{
}

void CDungeonProcessorBase::Init(CDungeonMgr* pParent)
{
	m_pParent = pParent;
}