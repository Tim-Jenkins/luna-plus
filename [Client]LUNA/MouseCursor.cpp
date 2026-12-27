// MouseCursor.cpp: implementation of the CMouseCursor class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "MouseCursor.h"


//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
GLOBALTON(CMouseCursor)

namespace
{
	DWORD ReadDword( const BYTE* p ) { return p[0] | ( p[1] << 8 ) | ( p[2] << 16 ) | ( DWORD( p[3] ) << 24 ); }
	WORD ReadWord( const BYTE* p ) { return WORD( p[0] | ( p[1] << 8 ) ); }

	// The first image of a .cur (or .ico) file in memory, as an SDL cursor: a DIB with its AND
	// mask under it, 1, 4, 8, 24 or 32 bits a pixel.
	SDL_Cursor* CreateCursorFromCur( const BYTE* data, size_t size )
	{
		if( size < 6 + 16 || ReadWord( data ) != 0 || ReadWord( data + 4 ) == 0 )
			return 0;

		const BYTE* entry = data + 6;
		const int hotX = ReadWord( entry + 4 );
		const int hotY = ReadWord( entry + 6 );
		const DWORD imageSize = ReadDword( entry + 8 );
		const DWORD imageOffset = ReadDword( entry + 12 );

		if( imageOffset >= size || imageSize > size - imageOffset )
			return 0;

		const BYTE* image = data + imageOffset;
		SDL_Surface* surface = 0;

		// The game's cursors are all DIBs; a PNG image is left to the system's arrow.
		if( imageSize < 40 || 0 == memcmp( image, "\x89PNG", 4 ) )
			return 0;

		{
			const int width = int( ReadDword( image + 4 ) );
			const int height = int( ReadDword( image + 8 ) ) / 2;	// the image and its mask
			const int bitCount = ReadWord( image + 14 );
			DWORD colorsUsed = ReadDword( image + 32 );
			const DWORD headerSize = ReadDword( image );

			if( width <= 0 || width > 256 || height <= 0 || height > 256 || headerSize < 40 || headerSize > imageSize )
				return 0;
			if( bitCount != 1 && bitCount != 4 && bitCount != 8 && bitCount != 24 && bitCount != 32 )
				return 0;
			if( bitCount <= 8 && colorsUsed == 0 )
				colorsUsed = 1 << bitCount;
			if( bitCount > 8 )
				colorsUsed = 0;

			const BYTE* palette = image + headerSize;
			const BYTE* bits = palette + colorsUsed * 4;
			const int stride = ( ( width * bitCount + 31 ) / 32 ) * 4;
			const BYTE* mask = bits + stride * height;
			const int maskStride = ( ( width + 31 ) / 32 ) * 4;

			if( size_t( mask + maskStride * height - data ) > size )
				return 0;

			surface = SDL_CreateSurface( width, height, SDL_PIXELFORMAT_ARGB8888 );
			if( ! surface )
				return 0;

			// A 32-bit image has its own alpha, unless every pixel's is 0 (older files).
			BOOL hasAlpha = FALSE;
			if( bitCount == 32 )
			{
				for( int i = 0; i < width * height && ! hasAlpha; ++i )
					hasAlpha = bits[i * 4 + 3] != 0;
			}

			for( int y = 0; y < height; ++y )
			{
				// DIBs are stored bottom up.
				const BYTE* row = bits + ( height - 1 - y ) * stride;
				const BYTE* maskRow = mask + ( height - 1 - y ) * maskStride;
				Uint32* out = (Uint32*)( (BYTE*)surface->pixels + y * surface->pitch );

				for( int x = 0; x < width; ++x )
				{
					BYTE b = 0, g = 0, r = 0, a = 255;

					if( bitCount == 32 || bitCount == 24 )
					{
						const BYTE* pixel = row + x * ( bitCount / 8 );
						b = pixel[0];
						g = pixel[1];
						r = pixel[2];
						if( hasAlpha )
							a = pixel[3];
					}
					else
					{
						int index = 0;
						if( bitCount == 8 )
							index = row[x];
						else if( bitCount == 4 )
							index = ( row[x / 2] >> ( ( x % 2 ) ? 0 : 4 ) ) & 0x0F;
						else
							index = ( row[x / 8] >> ( 7 - x % 8 ) ) & 0x01;

						if( DWORD( index ) < colorsUsed )
						{
							b = palette[index * 4];
							g = palette[index * 4 + 1];
							r = palette[index * 4 + 2];
						}
					}

					// The AND mask's set bits are transparent (or, with colour, invert the screen,
					// which SDL can't do: they're left transparent).
					if( ! hasAlpha && ( ( maskRow[x / 8] >> ( 7 - x % 8 ) ) & 0x01 ) )
						a = 0;

					out[x] = ( Uint32( a ) << 24 ) | ( Uint32( r ) << 16 ) | ( Uint32( g ) << 8 ) | b;
				}
			}
		}

		if( ! surface )
			return 0;

		SDL_Cursor* const cursor = SDL_CreateColorCursor( surface, hotX, hotY );
		SDL_DestroySurface( surface );
		return cursor;
	}

	// A cursor file: a .cur, or an animated cursor (.ani, a RIFF file of .cur frames), of which
	// the first frame is used.
	SDL_Cursor* LoadCursorFile( const char* fileName )
	{
		size_t size = 0;
		BYTE* const data = (BYTE*)SDL_LoadFile( fileName, &size );
		if( ! data )
			return 0;

		SDL_Cursor* cursor = 0;
		if( size > 12 && 0 == memcmp( data, "RIFF", 4 ) )
		{
			for( size_t i = 12; i + 8 <= size; ++i )
			{
				if( 0 == memcmp( data + i, "icon", 4 ) )
				{
					const DWORD chunkSize = ReadDword( data + i + 4 );
					if( chunkSize <= size - i - 8 )
						cursor = CreateCursorFromCur( data + i + 8, chunkSize );
					break;
				}
			}
		}
		else
		{
			cursor = CreateCursorFromCur( data, size );
		}

		SDL_free( data );

		// Without its file, a cursor is the system's arrow.
		return cursor ? cursor : SDL_CreateSystemCursor( SDL_SYSTEM_CURSOR_DEFAULT );
	}
}


CMouseCursor::CMouseCursor()
{

}

CMouseCursor::~CMouseCursor()
{

}


void CMouseCursor::Init()
{
//	ShowCursor(TRUE);

//	m_hCursor[eCURSOR_DEFAULT] = LoadCursorFile("Cursor/default.cur");
//	m_hCursor[eCURSOR_ATTACK] = LoadCursorFile("Cursor/attack.cur");
//	m_hCursor[eCURSOR_ITEMSELECT] = LoadCursorFile("Cursor/ItemSelect.cur");
//	m_hCursor[eCURSOR_DEALER] = LoadCursorFile("Cursor/dealer.cur");
//	m_hCursor[eCURSOR_DONTMOVE] = LoadCursorFile("Cursor/dontmove.cur");

	m_bActive = FALSE;

	m_hCursor[eCURSOR_DEFAULT]		= LoadCursorFile("./Data/Interface/2DImage/mouse/default.cur");
	m_hCursor[eCURSOR_ATTACK]		= LoadCursorFile("./Data/Interface/2DImage/mouse/attack.cur");
	m_hCursor[eCURSOR_ITEMSELECT]	= LoadCursorFile("./Data/Interface/2DImage/mouse/itemsel.cur");
	m_hCursor[eCURSOR_ITEMDRAGGING]	= LoadCursorFile("./Data/Interface/2DImage/mouse/itemsel.cur");
	m_hCursor[eCURSOR_DEALER]		= LoadCursorFile("./Data/Interface/2DImage/mouse/dealer.cur");
	//m_hCursor[eCURSOR_CANTMOVE]		= LoadCursorFile("./Data/Interface/2DImage/mouse/cantmove.cur");
	m_hCursor[eCURSOR_CANTMOVE]		= LoadCursorFile("./Data/Interface/2DImage/mouse/scv.cur");
	m_hCursor[eCURSOR_DEFAULTCHEAT] = LoadCursorFile("./Data/Interface/2DImage/mouse/defaultcheat.cur");
	m_hCursor[eCURSOR_HOUSING_CANNOT_INSTALL] = LoadCursorFile("./Data/Interface/2DImage/mouse/Housing_fail.cur");
	m_hCursor[eCURSOR_VEHICLE]		= LoadCursorFile("./Data/Interface/2DImage/mouse/vehicle.cur");
	m_hCursor[eCURSOR_HOUSING_ACTION_FURNITURE]	= LoadCursorFile("./Data/Interface/2DImage/mouse/Housing_Action.cur");

/*
	m_hCursor[eCURSOR_DEFAULT]		= LoadCursor( hInstance, MAKEINTRESOURCE(IDC_CURSOR_DEFAULT) );
	m_hCursor[eCURSOR_ATTACK]		= LoadCursor( hInstance, MAKEINTRESOURCE(IDC_CURSOR_ATTACK) );
	m_hCursor[eCURSOR_ITEMSELECT]	= LoadCursor( hInstance, MAKEINTRESOURCE(IDC_CURSOR_SELECT) );
	m_hCursor[eCURSOR_ITEMDRAGGING]	= LoadCursor( hInstance, MAKEINTRESOURCE(IDC_CURSOR_SELECT) );
	m_hCursor[eCURSOR_DEALER]		= LoadCursor( hInstance, MAKEINTRESOURCE(IDC_CURSOR_SPEECH) );
	m_hCursor[eCURSOR_CANTMOVE]		= LoadCursor( hInstance, MAKEINTRESOURCE(IDC_CURSOR_CANTMOVE) );
	m_hCursor[eCURSOR_DEFAULTCHEAT] = LoadCursor( hInstance, MAKEINTRESOURCE(IDC_CURSOR_DOT) );
*/
	m_curCursor = eCURSOR_DEFAULT;
	SDL_SetCursor( m_hCursor[m_curCursor] );
	
	m_bCheatCursor = FALSE;
	
//	GetClipCursor(&m_rcOldClip); 
//	GetWindowRect(GetActiveWindow(), &m_rcClip); 
//	ClipCursor(&m_rcClip);
}

void CMouseCursor::Release()
{
	for( int i = 0; i < eCURSOR_MAX; ++i )
	{
		if( m_hCursor[i] )
			SDL_DestroyCursor( m_hCursor[i] );
		m_hCursor[i] = 0;
	}

//	ClipCursor(&m_rcOldClip);
/*
//	BOOL b;
	DeleteObject( m_hCursor[eCURSOR_DEFAULT] );
//	b =
	DeleteObject( m_hCursor[eCURSOR_ATTACK] );
//	b =
	DeleteObject( m_hCursor[eCURSOR_ITEMSELECT] );
//	b =
	DeleteObject( m_hCursor[eCURSOR_ITEMDRAGGING] );	
//	b =
	DeleteObject( m_hCursor[eCURSOR_DEALER] );
//	b =
	DeleteObject( m_hCursor[eCURSOR_CANTMOVE] );
//	b =
	DeleteObject( m_hCursor[eCURSOR_DEFAULTCHEAT] );
*/
}

void CMouseCursor::Process()
{
	SDL_SetCursor(m_hCursor[m_curCursor]);
}

void CMouseCursor::SetCursor( eCURSOR cursor )
{
#ifdef _GMTOOL_
//	if( CURSOR->GetCursor() == eCURSOR_DEFAULTCHEAT )
//		return;
	if( m_bCheatCursor )
		return;
#endif

	if( m_curCursor == cursor ) return;
	
	m_curCursor = cursor;
	SDL_SetCursor(m_hCursor[m_curCursor]);
}

void CMouseCursor::SetActive( BOOL bActive )
{
	if( m_bActive == bActive ) return;	//showcursor가 같은 인자로 계속 호출되는것 방지
										//show, hide는 누적된다. 그러므로 반복호출되면 
										//커서가 안보이거나 안없어지는 경우가 있다.
	m_bActive = bActive;
	if( bActive )
	{
		SDL_SetCursor(m_hCursor[m_curCursor]);
		SDL_ShowCursor();
	}
	else
	{
		SDL_HideCursor();
	}
}

void CMouseCursor::SetCheatMode( BOOL bCheatMode )
{
	if( m_bCheatCursor == bCheatMode )
		return;

	if( bCheatMode )
		SetCursor(eCURSOR_DEFAULTCHEAT);
	else
		SetCursor(eCURSOR_DEFAULT);

	m_bCheatCursor = bCheatMode;

	SetActive( TRUE );
}

