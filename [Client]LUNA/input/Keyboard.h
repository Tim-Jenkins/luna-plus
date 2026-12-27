// Keyboard.h: interface for the CKeyboard class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_KEYBOARD_H__66F7202D_E3A3_4262_8EAD_804E65D6653F__INCLUDED_)
#define AFX_KEYBOARD_H__66F7202D_E3A3_4262_8EAD_804E65D6653F__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

/*
// Å° ÄÚµå ( Virtual-Key ÄÚµå¿Í °°´Ù. )
#define KEY_LBUTTON     0x0001            // Left mouse button
#define KEY_RBUTTON     0x0002            // Right mouse button
#define KEY_CANCEL      0x0003            // Used for control-break processing
#define KEY_MBUTTON     0x0004            // Middle mouse button (3-button mouse)
#define KEY_BACK        0x0008            // BACKSPACE key
#define KEY_TAB         0x0009            // TAB key
#define KEY_CLEAR       0x000C            // CLEAR key                                                                
#define KEY_RETURN      0x000D            // RETURN key
#define KEY_SHIFT       0x0010            // SHIFT key
#define KEY_CONTROL     0x0011            // CONTROL key
#define KEY_MENU        0x0012            // MENU key
#define KEY_PAUSE       0x0013            // PAUSE key
#define KEY_CAPITAL     0x0014            // CAPITAL key
#define KEY_ESCAPE      0x001B            // ESCAPE key
#define KEY_SPACE       0x0020            // SPACEBAR
#define KEY_PGUP        0x0021            // PAGE UP key
#define KEY_PGDN        0x0022            // PAGE DOWN key
#define KEY_END         0x0023            // END key
#define KEY_HOME        0x0024            // HOME key
#define KEY_LEFT        0x0025            // LEFT ARROW key
#define KEY_UP          0x0026            // UP ARROW key
#define KEY_RIGHT       0x0027            // RIGHT ARROW key
#define KEY_DOWN        0x0028            // DOWN ARROW key
#define KEY_SELECT      0x0029            // SELECT key
#define KEY_EXCUTE      0x002B            // EXECUTE key
#define KEY_SNAPSHOT    0x002C            // PRINTSCREEN key for Windows version 3.0 and later
#define KEY_INSERT      0x002D            // INSERT key
#define KEY_DELETE      0x002E            // DELETE key
#define KEY_HELP        0x002F            // HELP key
#define KEY_0           0x0030            // 0 key
#define KEY_1           0x0031            // 1 key
#define KEY_2           0x0032            // 2 key
#define KEY_3           0x0033            // 3 key
#define KEY_4           0x0034            // 4 key
#define KEY_5           0x0035            // 5 key
#define KEY_6           0x0036            // 6 key
#define KEY_7           0x0037            // 7 key
#define KEY_8           0x0038            // 8 key
#define KEY_9           0x0039            // 9 key
#define KEY_A           0x0041            // A key
#define KEY_B           0x0042            // B key
#define KEY_C           0x0043            // C key
#define KEY_D           0x0044            // D key
#define KEY_E           0x0045            // E key
#define KEY_F           0x0046            // F key
#define KEY_G           0x0047            // G key
#define KEY_H           0x0048            // H key
#define KEY_I           0x0049            // I key
#define KEY_J           0x004A            // J key
#define KEY_K           0x004B            // K key
#define KEY_L           0x004C            // L key
#define KEY_M           0x004D            // M key
#define KEY_N           0x004E            // N key
#define KEY_O           0x004F            // O key
#define KEY_P           0x0050            // P key
#define KEY_Q           0x0051            // Q key
#define KEY_R           0x0052            // R key
#define KEY_S           0x0053            // S key
#define KEY_T           0x0054            // T key
#define KEY_U           0x0055            // U key
#define KEY_V           0x0056            // V key
#define KEY_W           0x0057            // W key
#define KEY_X           0x0058            // X key
#define KEY_Y           0x0059            // Y key
#define KEY_Z           0x005A            // Z key
#define KEY_PAD0        0x0060            // Numeric key pad 0 key
#define KEY_PAD1        0x0061            // Numeric key pad 1 key
#define KEY_PAD2        0x0062            // Numeric key pad 2 key
#define KEY_PAD3        0x0063            // Numeric key pad 3 key
#define KEY_PAD4        0x0064            // Numeric key pad 4 key
#define KEY_PAD5        0x0065            // Numeric key pad 5 key
#define KEY_PAD6        0x0066            // Numeric key pad 6 key
#define KEY_PAD7        0x0067            // Numeric key pad 7 key
#define KEY_PAD8        0x0068            // Numeric key pad 8 key
#define KEY_PAD9        0x0069            // Numeric key pad 9 key
#define KEY_MULTIPLY    0x006A            // Multiply key
#define KEY_ADD         0x006B            // Add key
#define KEY_SEPARATER   0x006C            // Separater key
#define KEY_SUBTRACT    0x006D            // Subtract key
#define KEY_DECIMAL     0x006E            // Decimal key
#define KEY_DIVIDE      0x006F            // Divide key
#define KEY_F1          0x0070            // F1 key
#define KEY_F2          0x0071            // F2 key
#define KEY_F3          0x0072            // F3 key
#define KEY_F4          0x0073            // F4 key
#define KEY_F5          0x0074            // F5 key
#define KEY_F6          0x0075            // F6 key
#define KEY_F7          0x0076            // F7 key
#define KEY_F8          0x0077            // F8 key
#define KEY_F9          0x0078            // F9 key
#define KEY_F10         0x0079            // F10 key
#define KEY_F11         0x007A            // F11 key
#define KEY_F12         0x007B            // F12 key
#define KEY_F13         0x007C            // F13 key
#define KEY_F14         0x007D            // F14 key
#define KEY_F15         0x007E            // F15 key
#define KEY_F16         0x007F            // F16 key
#define KEY_NUMLOCK     0x0090            // NUM LOCK key
#define KEY_OEM_SCROLL  0x0091            // SCROLL LOCK key
#define KEY_OEM_1       0x00BA            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_PLUS    0x00BB            // Plus (+) key
#define KEY_OEM_COMMA   0x00BC            // Comma (,) key
#define KEY_OEM_MINUS   0x00BD            // Minus (-) key
#define KEY_OEM_PERIOD  0x00BE            // Period (.) key
#define KEY_OEM_2       0x00BF            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_3       0x00C0            // ( ~ ) Å°, Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_4       0x00DB            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_5       0x00DC            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_6       0x00DD            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_7       0x00DE            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_8       0x00DF            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_9       0x00E0            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_OEM_102     0x00E2            // <> or \| on enhanced, non-U.S. IBM-compatible 102-key keyboard
*/


//
#define KEYBOARD_BUFFER			32
//

// The key codes are DirectInput's (DIK_*), which are the keyboard's scan codes: the key settings
// (MacroUserSet.mcr) store them. Keys arrive as SDL events, translated by KeyFromScancode (#85).


#define KEY_BACK        0x0E          // BACKSPACE key
#define KEY_TAB         0x0F           // TAB key
#define KEY_RETURN      0x1C        // RETURN key
#define KEY_PADENTER	0x9C		//NUMPAD ENTER key
#define KEY_SHIFT       0x2A        // SHIFT key
#define KEY_RSHIFT       0x36        // SHIFT key
#define KEY_CONTROL     0x1D      // CONTROL key
#define KEY_MENU        0x38            // MENU key
#define KEY_PAUSE       0xC5            // PAUSE key
#define KEY_CAPITAL     0x3A            // CAPITAL key
#define KEY_ESCAPE      0x01            // ESCAPE key
#define KEY_SPACE       0x39            // SPACEBAR
#define KEY_PGUP        0xC9            // PAGE UP key
#define KEY_PGDN        0xD1            // PAGE DOWN key
#define KEY_END         0xCF            // END key
#define KEY_HOME        0xC7            // HOME key
#define KEY_LEFT        0xCB            // LEFT ARROW key
#define KEY_UP          0xC8            // UP ARROW key
#define KEY_RIGHT       0xCD            // RIGHT ARROW key
#define KEY_DOWN        0xD0            // DOWN ARROW key
#define KEY_SNAPSHOT    0xB7            // PRINTSCREEN key for Windows version 3.0 and later
#define KEY_INSERT      0xD2            // INSERT key
#define KEY_DELETE      0xD3            // DELETE key
#define KEY_0           0x0B            // 0 key
#define KEY_1           0x02            // 1 key
#define KEY_2           0x03            // 2 key
#define KEY_3           0x04            // 3 key
#define KEY_4           0x05            // 4 key
#define KEY_5           0x06            // 5 key
#define KEY_6           0x07            // 6 key
#define KEY_7           0x08            // 7 key
#define KEY_8           0x09            // 8 key
#define KEY_9           0x0A            // 9 key
#define KEY_A           0x1E            // A key
#define KEY_B           0x30            // B key
#define KEY_C           0x2E            // C key
#define KEY_D           0x20            // D key
#define KEY_E           0x12            // E key
#define KEY_F           0x21            // F key
#define KEY_G           0x22            // G key
#define KEY_H           0x23            // H key
#define KEY_I           0x17            // I key
#define KEY_J           0x24            // J key
#define KEY_K           0x25            // K key
#define KEY_L           0x26            // L key
#define KEY_M           0x32            // M key
#define KEY_N           0x31            // N key
#define KEY_O           0x18            // O key
#define KEY_P           0x19            // P key
#define KEY_Q           0x10            // Q key
#define KEY_R           0x13            // R key
#define KEY_S           0x1F            // S key
#define KEY_T           0x14            // T key
#define KEY_U           0x16            // U key
#define KEY_V           0x2F            // V key
#define KEY_W           0x11            // W key
#define KEY_X           0x2D            // X key
#define KEY_Y           0x15            // Y key
#define KEY_Z           0x2C            // Z key
#define KEY_PAD0        0x52            // Numeric key pad 0 key
#define KEY_PAD1        0x4F            // Numeric key pad 1 key
#define KEY_PAD2        0x50            // Numeric key pad 2 key
#define KEY_PAD3        0x51            // Numeric key pad 3 key
#define KEY_PAD4        0x4B            // Numeric key pad 4 key
#define KEY_PAD5        0x4C            // Numeric key pad 5 key
#define KEY_PAD6        0x4D            // Numeric key pad 6 key
#define KEY_PAD7        0x47            // Numeric key pad 7 key
#define KEY_PAD8        0x48            // Numeric key pad 8 key
#define KEY_PAD9        0x49            // Numeric key pad 9 key
#define KEY_MULTIPLY    0x37            // NumericMultiply key
#define KEY_ADD         0x4E            // Numeric Add key
#define KEY_SUBTRACT    0x4A            // Numeric Subtract key
#define KEY_DECIMAL     0x53            // Numeric Decimal key
#define KEY_DIVIDE      0xB5            // Numeric Divide key
#define KEY_F1          0x3B            // F1 key
#define KEY_F2          0x3C            // F2 key
#define KEY_F3          0x3D            // F3 key
#define KEY_F4          0x3E            // F4 key
#define KEY_F5          0x3F            // F5 key
#define KEY_F6          0x40            // F6 key
#define KEY_F7          0x41            // F7 key
#define KEY_F8          0x42            // F8 key
#define KEY_F9          0x43            // F9 key
#define KEY_F10         0x44            // F10 key
#define KEY_F11         0x57            // F11 key
#define KEY_F12         0x58            // F12 key
#define KEY_F13         0x64            // F13 key
#define KEY_F14         0x65            // F14 key
#define KEY_F15         0x66            // F15 key
#define KEY_NUMLOCK     0x45            // NUM LOCK key
#define KEY_SCROLL		0x46            // SCROLL LOCK key
#define KEY_EQUALS		0x0D            // Plus (+) key
#define KEY_COMMA		0x33            // Comma (,) key
#define KEY_MINUS		0x0C            // Minus (-) key
#define KEY_PERIOD		0x34            // Period (.) key
#define KEY_SEMICOLON	0x27			// (:)
#define KEY_SLASH		0x35				//(/)
#define KEY_OEM_3       0x29            // ( ~ ) Å°, Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_LBRACKET	0x1A            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_RBRACKET	0x1B            // Keyboard-specific punctuation key (may not appear on every keyboard)
#define KEY_BACKSLASH	0x2B		//("\")
#define KEY_APOSTROPHE	0x28         //(')
#define KEY_OEM_102     0x56            // <> or \| on enhanced, non-U.S. IBM-compatible 102-key keyboard





// A key going down or up, as DirectInput's buffered data gave it: no auto-repeat.
struct sKEYEVENT
{
	DWORD	dwKey;		// KEY_*
	BOOL	bDown;
};

// The keys the window's event loop gives, for each frame. The window's events are taken as they
// come (OnKeyEvent); each frame takes up to KEYBOARD_BUFFER of them (UpdateKeyboardState), and the
// game goes through them with StartGetKeyState and GetNextKeyState, as it did with DirectInput.
class CKeyboard  
{

protected:

	enum { KEYBOARD_PENDING = 128 };
	sKEYEVENT	m_Pending[KEYBOARD_PENDING];
	DWORD		m_dwPending;

	sKEYEVENT	m_didodKey[KEYBOARD_BUFFER];

	DWORD	m_dwBufferedKeys;
	DWORD	m_dwBufferPos;

	BYTE	m_KeyPress[256];

	
public:
	
	CKeyboard();
	virtual ~CKeyboard();

	void Init();
	void Release();
	void OnKeyEvent( DWORD dwKey, BOOL bDown );
	void UpdateKeyboardState();

	void StartGetKeyState();
	BOOL GetNextKeyState();

	BOOL GetKeyDown( DWORD dwKey );
	BOOL GetKeyUp( DWORD dwKey );
	BOOL GetKeyPressed( DWORD dwKey );

	void ClearKeyState();
	
	BOOL IsEmptyKeyboardEvent();
};

// The KEY_* code of an SDL scan code, or 0 if the game has none for it.
DWORD KeyFromScancode( SDL_Scancode scancode );


#endif // !defined(AFX_KEYBOARD_H__66F7202D_E3A3_4262_8EAD_804E65D6653F__INCLUDED_)
