// Keyboard.cpp: implementation of the CKeyboard class.
//
// The keys came from DirectInput's buffered keyboard data until #85; they now come from the SDL
// window's key events, translated to the same codes (KEY_*, DirectInput's DIK_* values).
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "Keyboard.h"



//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CKeyboard::CKeyboard()
{
	m_dwPending = 0;
	ClearKeyState();
}

CKeyboard::~CKeyboard()
{
}

void CKeyboard::Init()
{
	ClearKeyState();
}


void CKeyboard::Release()
{
}


void CKeyboard::OnKeyEvent( DWORD dwKey, BOOL bDown )
{
	if( dwKey == 0 || dwKey >= sizeof( m_KeyPress ) )
		return;

	// DirectInput's buffer dropped what didn't fit too.
	if( m_dwPending >= KEYBOARD_PENDING )
		return;

	m_Pending[m_dwPending].dwKey = dwKey;
	m_Pending[m_dwPending].bDown = bDown;
	++m_dwPending;
}


void CKeyboard::UpdateKeyboardState()
{
	m_dwBufferedKeys = min( m_dwPending, DWORD(KEYBOARD_BUFFER) );
	memcpy( m_didodKey, m_Pending, m_dwBufferedKeys * sizeof( sKEYEVENT ) );

	// What didn't fit waits for the next frame, as it did in DirectInput's buffer.
	m_dwPending -= m_dwBufferedKeys;
	memmove( m_Pending, m_Pending + m_dwBufferedKeys, m_dwPending * sizeof( sKEYEVENT ) );

	m_dwBufferPos = m_dwBufferedKeys;
}


void CKeyboard::StartGetKeyState()
{
	m_dwBufferPos = 0;
}


BOOL CKeyboard::GetNextKeyState()
{
	++m_dwBufferPos;

	if( m_dwBufferPos > m_dwBufferedKeys )
		return FALSE;

//PressKey
	const sKEYEVENT& keyEvent = m_didodKey[m_dwBufferPos-1];
	m_KeyPress[keyEvent.dwKey] = keyEvent.bDown ? TRUE : FALSE;

	return TRUE;
}


BOOL CKeyboard::GetKeyDown( DWORD dwKey )
{
	if( m_dwBufferedKeys == 0 ) return FALSE;
	if( m_dwBufferPos > m_dwBufferedKeys || m_dwBufferPos < 1 )
	{
		return FALSE;
	}

	const sKEYEVENT& keyEvent = m_didodKey[m_dwBufferPos-1];
	return keyEvent.dwKey == dwKey && keyEvent.bDown;
}


BOOL CKeyboard::GetKeyUp( DWORD dwKey )
{
	if( m_dwBufferedKeys == 0 ) return FALSE;
	if( m_dwBufferPos > m_dwBufferedKeys || m_dwBufferPos < 1 )
		return FALSE;

	const sKEYEVENT& keyEvent = m_didodKey[m_dwBufferPos-1];
	return keyEvent.dwKey == dwKey && ! keyEvent.bDown;
}


BOOL CKeyboard::GetKeyPressed( DWORD dwKey )
{
	if( dwKey >= sizeof( m_KeyPress ) )
		return FALSE;

	return m_KeyPress[dwKey];
}



// Forgets every key: those pressed, and those not yet taken by a frame. DirectInput's callers did
// ClearKeyState and UpdateKeyboardState together to throw away what came in while the window
// wasn't active.
void CKeyboard::ClearKeyState()
{
	m_dwBufferedKeys	= 0;
	m_dwBufferPos		= 1;
	m_dwPending			= 0;

	ZeroMemory( m_KeyPress, sizeof( m_KeyPress ) );
}


BOOL CKeyboard::IsEmptyKeyboardEvent()
{
	if( m_dwBufferPos > m_dwBufferedKeys )
		return TRUE;

	return FALSE;
}


DWORD KeyFromScancode( SDL_Scancode scancode )
{
	switch( scancode )
	{
	case SDL_SCANCODE_ESCAPE:		return 0x01;
	case SDL_SCANCODE_1:			return 0x02;
	case SDL_SCANCODE_2:			return 0x03;
	case SDL_SCANCODE_3:			return 0x04;
	case SDL_SCANCODE_4:			return 0x05;
	case SDL_SCANCODE_5:			return 0x06;
	case SDL_SCANCODE_6:			return 0x07;
	case SDL_SCANCODE_7:			return 0x08;
	case SDL_SCANCODE_8:			return 0x09;
	case SDL_SCANCODE_9:			return 0x0A;
	case SDL_SCANCODE_0:			return 0x0B;
	case SDL_SCANCODE_MINUS:		return 0x0C;
	case SDL_SCANCODE_EQUALS:		return 0x0D;
	case SDL_SCANCODE_BACKSPACE:	return 0x0E;
	case SDL_SCANCODE_TAB:			return 0x0F;
	case SDL_SCANCODE_Q:			return 0x10;
	case SDL_SCANCODE_W:			return 0x11;
	case SDL_SCANCODE_E:			return 0x12;
	case SDL_SCANCODE_R:			return 0x13;
	case SDL_SCANCODE_T:			return 0x14;
	case SDL_SCANCODE_Y:			return 0x15;
	case SDL_SCANCODE_U:			return 0x16;
	case SDL_SCANCODE_I:			return 0x17;
	case SDL_SCANCODE_O:			return 0x18;
	case SDL_SCANCODE_P:			return 0x19;
	case SDL_SCANCODE_LEFTBRACKET:	return 0x1A;
	case SDL_SCANCODE_RIGHTBRACKET:	return 0x1B;
	case SDL_SCANCODE_RETURN:		return 0x1C;
	case SDL_SCANCODE_LCTRL:		return 0x1D;
	case SDL_SCANCODE_A:			return 0x1E;
	case SDL_SCANCODE_S:			return 0x1F;
	case SDL_SCANCODE_D:			return 0x20;
	case SDL_SCANCODE_F:			return 0x21;
	case SDL_SCANCODE_G:			return 0x22;
	case SDL_SCANCODE_H:			return 0x23;
	case SDL_SCANCODE_J:			return 0x24;
	case SDL_SCANCODE_K:			return 0x25;
	case SDL_SCANCODE_L:			return 0x26;
	case SDL_SCANCODE_SEMICOLON:	return 0x27;
	case SDL_SCANCODE_APOSTROPHE:	return 0x28;
	case SDL_SCANCODE_GRAVE:		return 0x29;
	case SDL_SCANCODE_LSHIFT:		return 0x2A;
	case SDL_SCANCODE_BACKSLASH:	return 0x2B;
	case SDL_SCANCODE_Z:			return 0x2C;
	case SDL_SCANCODE_X:			return 0x2D;
	case SDL_SCANCODE_C:			return 0x2E;
	case SDL_SCANCODE_V:			return 0x2F;
	case SDL_SCANCODE_B:			return 0x30;
	case SDL_SCANCODE_N:			return 0x31;
	case SDL_SCANCODE_M:			return 0x32;
	case SDL_SCANCODE_COMMA:		return 0x33;
	case SDL_SCANCODE_PERIOD:		return 0x34;
	case SDL_SCANCODE_SLASH:		return 0x35;
	case SDL_SCANCODE_RSHIFT:		return 0x36;
	case SDL_SCANCODE_KP_MULTIPLY:	return 0x37;
	case SDL_SCANCODE_LALT:			return 0x38;
	case SDL_SCANCODE_SPACE:		return 0x39;
	case SDL_SCANCODE_CAPSLOCK:		return 0x3A;
	case SDL_SCANCODE_F1:			return 0x3B;
	case SDL_SCANCODE_F2:			return 0x3C;
	case SDL_SCANCODE_F3:			return 0x3D;
	case SDL_SCANCODE_F4:			return 0x3E;
	case SDL_SCANCODE_F5:			return 0x3F;
	case SDL_SCANCODE_F6:			return 0x40;
	case SDL_SCANCODE_F7:			return 0x41;
	case SDL_SCANCODE_F8:			return 0x42;
	case SDL_SCANCODE_F9:			return 0x43;
	case SDL_SCANCODE_F10:			return 0x44;
	case SDL_SCANCODE_NUMLOCKCLEAR:	return 0x45;
	case SDL_SCANCODE_SCROLLLOCK:	return 0x46;
	case SDL_SCANCODE_KP_7:			return 0x47;
	case SDL_SCANCODE_KP_8:			return 0x48;
	case SDL_SCANCODE_KP_9:			return 0x49;
	case SDL_SCANCODE_KP_MINUS:		return 0x4A;
	case SDL_SCANCODE_KP_4:			return 0x4B;
	case SDL_SCANCODE_KP_5:			return 0x4C;
	case SDL_SCANCODE_KP_6:			return 0x4D;
	case SDL_SCANCODE_KP_PLUS:		return 0x4E;
	case SDL_SCANCODE_KP_1:			return 0x4F;
	case SDL_SCANCODE_KP_2:			return 0x50;
	case SDL_SCANCODE_KP_3:			return 0x51;
	case SDL_SCANCODE_KP_0:			return 0x52;
	case SDL_SCANCODE_KP_PERIOD:	return 0x53;
	case SDL_SCANCODE_NONUSBACKSLASH:	return 0x56;	// DIK_OEM_102
	case SDL_SCANCODE_F11:			return 0x57;
	case SDL_SCANCODE_F12:			return 0x58;
	case SDL_SCANCODE_F13:			return 0x64;
	case SDL_SCANCODE_F14:			return 0x65;
	case SDL_SCANCODE_F15:			return 0x66;
	case SDL_SCANCODE_KP_EQUALS:	return 0x8D;
	case SDL_SCANCODE_KP_ENTER:		return 0x9C;
	case SDL_SCANCODE_RCTRL:		return 0x9D;
	case SDL_SCANCODE_KP_DIVIDE:	return 0xB5;
	case SDL_SCANCODE_PRINTSCREEN:	return 0xB7;	// DIK_SYSRQ
	case SDL_SCANCODE_RALT:			return 0xB8;
	case SDL_SCANCODE_PAUSE:		return 0xC5;
	case SDL_SCANCODE_HOME:			return 0xC7;
	case SDL_SCANCODE_UP:			return 0xC8;
	case SDL_SCANCODE_PAGEUP:		return 0xC9;
	case SDL_SCANCODE_LEFT:			return 0xCB;
	case SDL_SCANCODE_RIGHT:		return 0xCD;
	case SDL_SCANCODE_END:			return 0xCF;
	case SDL_SCANCODE_DOWN:			return 0xD0;
	case SDL_SCANCODE_PAGEDOWN:		return 0xD1;
	case SDL_SCANCODE_INSERT:		return 0xD2;
	case SDL_SCANCODE_DELETE:		return 0xD3;
	case SDL_SCANCODE_LGUI:			return 0xDB;
	case SDL_SCANCODE_RGUI:			return 0xDC;
	case SDL_SCANCODE_APPLICATION:	return 0xDD;
	default:						return 0;
	}
}
