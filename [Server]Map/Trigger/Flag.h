#pragma once

#include "Pool.h"

namespace Trigger
{
	enum eOwner : int;

	class CFlag : public CPoolObject
	{
	public:
		void SetValue(DWORD);
		DWORD GetValue() const;
	}
}