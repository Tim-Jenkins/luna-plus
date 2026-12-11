// CIndexGenerator: hands out indexes from a fixed range and takes them back.
//
// The original only existed as a prebuilt 32-bit VS2003 library (IndexGenerator.lib), which a
// 64-bit build can't link. This source was written from its disassembly and behaves the same
// (#10): a ring of free indexes, one slot larger than the range, so a full ring and an empty one
// differ.
#include "IndexGenerator.h"

CIndexGenerator::CIndexGenerator() :
	m_pIndexTable(0),
	front(0),
	rear(0),
	m_dwMaxIndexNum(0),
	m_dwStartIndex(0)
{}

CIndexGenerator::~CIndexGenerator()
{
	Release();
}

// Makes the indexes startIdx .. startIdx + dwMaxIndexNum - 1 available. A startIdx of 0 is
// refused, because GenerateIndex returns 0 when it has nothing left.
void CIndexGenerator::Init(DWORD dwMaxIndexNum, DWORD startIdx)
{
	if(startIdx < 1)
	{
		return;
	}

	m_dwStartIndex = startIdx;
	m_dwMaxIndexNum = dwMaxIndexNum + 1;
	m_pIndexTable = new DWORD[m_dwMaxIndexNum];
	m_pIndexTable[0] = 0;

	for(DWORD i = 0; i < m_dwMaxIndexNum - 1; ++i)
	{
		ReleaseIndex(startIdx + i);
	}
}

void CIndexGenerator::Release()
{
	delete[] m_pIndexTable;
	m_pIndexTable = 0;
	front = 0;
	rear = 0;
	m_dwMaxIndexNum = 0;
}

// Returns a free index, or 0 when none is left.
DWORD CIndexGenerator::GenerateIndex()
{
	if(rear == front)
	{
		return 0;
	}

	front = (front + 1) % m_dwMaxIndexNum;
	return m_pIndexTable[front];
}

// Gives an index back. Returns FALSE, and keeps nothing, when every index is already free.
BOOL CIndexGenerator::ReleaseIndex(DWORD dwIndex)
{
	const DWORD next = (rear + 1) % m_dwMaxIndexNum;

	if(next == front)
	{
		return FALSE;
	}

	rear = next;
	m_pIndexTable[rear] = dwIndex;
	return TRUE;
}
