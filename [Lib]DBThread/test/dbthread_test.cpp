// dbthread_test: runs queries through DBThread against a real SQL Server, as the servers do (#12).
//
// It sets DBThread up as CDataBase::Init does ([CC]ServerModule/DataBase.cpp): a query thread,
// results handed back through ProcessingDBMessage. It needs an ODBC data source for the database:
//
//   dbthread_test [DSN [user [password]]]     defaults: LUNA_GAMEDB GameSrv luna
//
// docs/linux.md says how to set the data sources up. It exits 0 if every check passes.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../DBThreadInterface.h"
#include "../dbthread_guid.h"

extern "C" HRESULT CreateDBThread(REFIID riid, void** ppv);	// DBThreadFactory.cpp

namespace
{
	int failures = 0;

	void Check(bool ok, const char* what)
	{
		printf("%s %s\n", ok ? "ok  " : "FAIL", what);
		if (!ok)
			++failures;
	}

	#define CHECK(expression) Check((expression), #expression)

	void WriteMessage(char* message)
	{
		printf("[db] %s\n", message);
	}

	// The last result ReadDBResult got. The test sends one query at a time.
	struct Result
	{
		bool arrived;
		BYTE type;
		DWORD rows;
		DWORD_PTR data;
		LPDBMESSAGE message;
	} result;

	void ReadDBResult(DWORD_PTR ret, LPDBMESSAGE message)
	{
		result.arrived = true;
		result.type = message->bFNNo;
		result.rows = message->dwResult;
		result.data = ret;
		result.message = message;
	}

	IDBThread* db = NULL;

	// Sends one query of the given type (101 free, 104 large, 105 middle) and waits for its result,
	// as the servers' main loop does with ProcessingDBMessage.
	bool Query(BYTE type, const char* text)
	{
		LPDBFreeQuery data = (LPDBFreeQuery)db->GetDBMessageStackMemory();
		LPDBMESSAGE message = (LPDBMESSAGE)db->GetDBMessageMemory();
		if (!data || !message)
			return false;
		data->pCon = db->GetAdMinCon();
		snprintf(data->szBuffer, sizeof(data->szBuffer), "%s", text);
		memset(message, 0, sizeof(*message));
		message->bFNNo = type;
		message->pData = data;

		memset(&result, 0, sizeof(result));
		db->SendMessageDB(message);
		for (int waited = 0; !result.arrived && waited < 10000; waited += 10)
		{
			db->ProcessingDBMessage();
			if (!result.arrived)
				Sleep(10);
		}
		return result.arrived;
	}

	// What the servers' result handlers do once they have read a result.
	void Free()
	{
		db->DeleteThisPointer(result.type, (LPVOID)result.data);
		db->FreeThisMemory(result.message, result.message->pData);
	}

	template<class Row>
	const char* Column(int row, int column)
	{
		return (const char*)((Row*)result.data)[row].Data[column];
	}
}

int main(int argc, char** argv)
{
	char dsn[128] = "LUNA_GAMEDB", user[128] = "GameSrv", password[128] = "luna";
	if (argc > 1) snprintf(dsn, sizeof(dsn), "%s", argv[1]);
	if (argc > 2) snprintf(user, sizeof(user), "%s", argv[2]);
	if (argc > 3) snprintf(password, sizeof(password), "%s", argv[3]);

	HRESULT created = CreateDBThread(IID_DBTHREAD_DLL, (void**)&db);
	CHECK(SUCCEEDED(created) && db);
	if (!db)
		return 1;

	DESC_DBTHREAD desc;
	memset(&desc, 0, sizeof(desc));
	desc.bUsingDLL = TRUE;
	desc.bUsingThread = TRUE;
	desc.bUsingEventObject = TRUE;
	desc.hWndToPostMessage = GetActiveWindow();
	desc.ReadDBResult = ReadDBResult;
	desc.WriteMessage = WriteMessage;
	desc.dwMessageMaxSize = 30;
	desc.dwNumofMessage = 16;
	desc.dwNumofResult = 16;
	desc.dwResultMaxSize = sizeof(QUERYST) * MAX_ROW_NUM;
	desc.dwSizeofStack = sizeof(DBFreeQuery);
	strcpy(desc.AdminCursor, "Cursor");
	strcpy(desc.ClientCursor, "Cursor");
	strcpy(desc.DBName, dsn);
	strcpy(desc.AdminID, user);
	strcpy(desc.ClientID, user);
	strcpy(desc.AdminPW, password);
	strcpy(desc.ClientPW, password);
	const BOOL connected = db->CreateDBThread(&desc);
	CHECK(connected);
	if (!connected)
	{
		printf("Can't connect to data source %s as %s\n", dsn, user);
		return 1;
	}

	// A free query: columns come back as text, up to 16 characters
	CHECK(Query(101, "SELECT 42, 'luna', DB_NAME()"));
	CHECK(result.rows == 1);
	if (result.rows == 1)
	{
		CHECK(strcmp(Column<QUERYST>(0, 0), "42") == 0);
		CHECK(strcmp(Column<QUERYST>(0, 1), "luna") == 0);
		CHECK(((LPQUERY)result.data)[0].nNum == 3);
	}
	Free();

	// Several rows
	CHECK(Query(101, "SELECT TOP 5 number FROM master..spt_values WHERE type = 'P' ORDER BY number"));
	CHECK(result.rows == 5);
	if (result.rows == 5)
		CHECK(strcmp(Column<QUERYST>(4, 0), "4") == 0);
	Free();

	// A middle query: columns up to 310 characters
	CHECK(Query(105, "SELECT REPLICATE('m', 300), 7"));
	CHECK(result.rows == 1);
	if (result.rows == 1)
	{
		CHECK(strlen(Column<MIDDLEQUERYST>(0, 0)) == 300);
		CHECK(strcmp(Column<MIDDLEQUERYST>(0, 1), "7") == 0);
	}
	Free();

	// A large query: columns up to 6143 characters
	CHECK(Query(104, "SELECT REPLICATE(CAST('l' AS varchar(max)), 6000)"));
	CHECK(result.rows == 1);
	if (result.rows == 1)
		CHECK(strlen(Column<LARGEQUERYST>(0, 0)) == 6000);
	Free();

	// A stored procedure call, as most of the servers' queries are; no rows
	CHECK(Query(101, "EXEC sp_executesql N'SET NOCOUNT ON'"));
	CHECK(result.rows == 0);
	Free();

	// A query that fails still comes back, with no rows
	CHECK(Query(101, "SELECT * FROM no_such_table_here"));
	CHECK(result.rows == 0);
	Free();

	CHECK(db->GetUnusedDBMemoryNum() == desc.dwNumofMessage);
	CHECK(db->GetUnusedStackMemoryNum() == desc.dwNumofMessage);
	db->Release();

	printf(failures ? "%d failed\n" : "all passed\n", failures);
	return failures ? 1 : 0;
}
