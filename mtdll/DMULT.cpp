// Hilfsbibliothek zum Laden von MTDLL COM Servern in eigene Threads

#include "stdafx.h"


// REGFREE ADD >>>----------------------------------------------------
// Activation-Context-Unterstützung für reg-free COM
// (nutzt optional eine "DMULT.dll.manifest" im gleichen Ordner)

static HMODULE g_hModule = NULL;   // in DllMain gesetzt

class CActCtxScope
{
public:
	CActCtxScope(LPCWSTR lpManifestName = L"DMULT.dll.manifest")
		: m_hActCtx(INVALID_HANDLE_VALUE),
		  m_cookie(0),
		  m_bActivated(FALSE)
	{
		// Ohne Modulhandle können wir keinen Pfad bestimmen
		if (!g_hModule)
			return;

		wchar_t szPath[MAX_PATH] = { 0 };
		if (!GetModuleFileNameW(g_hModule, szPath, MAX_PATH))
			return;

		// Verzeichnis abtrennen
		wchar_t szManifest[MAX_PATH] = { 0 };
		lstrcpynW(szManifest, szPath, MAX_PATH);

		for (int i = lstrlenW(szManifest) - 1; i >= 0; --i)
		{
			if (szManifest[i] == L'\\' || szManifest[i] == L'/')
			{
				szManifest[i + 1] = L'\0';
				break;
			}
		}

		// Manifestdatei anhängen: <Ordner>\DMULT.dll.manifest
		lstrcatW(szManifest, lpManifestName);

		ACTCTXW act;
		ZeroMemory(&act, sizeof(act));
		act.cbSize = sizeof(act);
		act.lpSource = szManifest;

		m_hActCtx = CreateActCtxW(&act);
		if (m_hActCtx == INVALID_HANDLE_VALUE)
			return;

		if (ActivateActCtx(m_hActCtx, &m_cookie))
			m_bActivated = TRUE;
	}

	~CActCtxScope()
	{
		if (m_bActivated)
			DeactivateActCtx(0, m_cookie);

		if (m_hActCtx != INVALID_HANDLE_VALUE)
			ReleaseActCtx(m_hActCtx);
	}

private:
	HANDLE    m_hActCtx;
	ULONG_PTR m_cookie;
	BOOL      m_bActivated;
};

// REGFREE ADD <<<----------------------------------------------------


//===================================================================
// Parameterstruktur für CreateObjectWithString
//===================================================================
struct CREATETHREADWITHSTRING {
	CString strClass;
	CString strMethod;
	CString strParameter;
} ;

DWORD WINAPI CreateObjectWithString( LPVOID pVoid )
{

	//-----------------------------------------------------------------
	// Vorbereitungen treffen
	//-----------------------------------------------------------------
	CREATETHREADWITHSTRING *pParam = (CREATETHREADWITHSTRING *) pVoid;
	BOOL bOK = TRUE;

	// REGFREE ADD >>> Aktivierungskontext für diesen Thread aktivieren
	CActCtxScope actCtx;
	// REGFREE ADD <<<

	//-----------------------------------------------------------------
	// Ein neues Apartment anlegen
	//-----------------------------------------------------------------
	if( bOK ) {
		HRESULT hr = CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );
		if( !(hr==S_OK || hr==S_FALSE) )
		{
			return FALSE;
		}
	}

	//-----------------------------------------------------------------
	// Als Parameter erhalten wir nur die ProgID. Daher müssen wir nun
	// deren CLSID ermitteln
	//-----------------------------------------------------------------
	CLSID clsidMTDLL;
	if( bOK ) {
		BSTR bstrClass = pParam->strClass.AllocSysString();

		// REGFREE CHANGE >>>------------------------------------------------
		// Bisher: CLSIDFromString(...) (nur "{GUID}")
		// Neu:    Wenn das fehlschlägt, CLSIDFromProgID(...) versuchen.
		//         In Kombination mit aktiviertem ActCtx kann das reg-free
		//         (über DMULT.dll.manifest) funktionieren.
		HRESULT hr = CLSIDFromString( bstrClass, &clsidMTDLL );
		if( FAILED(hr) ) {
			hr = CLSIDFromProgID( bstrClass, &clsidMTDLL );
		}
		// REGFREE CHANGE <<<------------------------------------------------

		SysFreeString( bstrClass );
		if( FAILED(hr) ) {
			bOK = FALSE;
		}
	}

	//-----------------------------------------------------------------
	// Mit der CLSID können wir den Server jetzt laden
	//-----------------------------------------------------------------
	IDispatch *pdisp = NULL;
	if( bOK ) {
		HRESULT hr = CoCreateInstance( 
			clsidMTDLL, NULL, CLSCTX_ALL, IID_IDispatch, (LPVOID*) &pdisp
		);
		if( FAILED(hr) ) {
			pdisp = NULL;
			bOK = FALSE;
		}
	}

	//-----------------------------------------------------------------
	// Jede Methode hat eine eindeutige ID. Diese ID ermitteln wir nun
	// für den übergebenen Methodennamen.
	//-----------------------------------------------------------------
	DISPID dispid;
	if( bOK ) {
		BSTR bstrMethod = pParam->strMethod.AllocSysString();
		HRESULT hr = pdisp->GetIDsOfNames( 
			IID_NULL, &bstrMethod, 1, LOCALE_USER_DEFAULT, &dispid
		);
		SysFreeString( bstrMethod );
		if( FAILED(hr) ) {
			bOK = FALSE;
		};
	}

	//-----------------------------------------------------------------
	// Parameter an COM Server müssen extra aufbereitet werden. 
	// Achtung: Mehrere Parameter werden rückwärts angegeben. 0 ist der
	//          letzte Parameter.
	//-----------------------------------------------------------------
	VARIANTARG varg[1];
	BSTR bstrParameter = NULL;
	if( bOK ) {
		bstrParameter = pParam->strParameter.AllocSysString();
		varg[0].vt = VT_BSTR ;
		varg[0].bstrVal = bstrParameter;
	}

	//-----------------------------------------------------------------
	// Mit der DISPID und dem Parameter nun die Methode ausführen.
	//-----------------------------------------------------------------
	if( bOK ) {
		DISPPARAMS dispparms = {varg, NULL, 1, 0};
		HRESULT hr = pdisp->Invoke( 
			dispid, 
			IID_NULL,
			LOCALE_USER_DEFAULT, 
			DISPATCH_METHOD, 
			&dispparms,
			NULL,
			NULL,
			NULL 
		);
		if( FAILED(hr) ) {
			bOK = FALSE;
		}
	}
	
	//-----------------------------------------------------------------
	// Wenn bstrParameter belegt wurde, diesen freigeben
	//-----------------------------------------------------------------
	if( bstrParameter != NULL ) {
		SysFreeString(bstrParameter);
	}

	//-----------------------------------------------------------------
	// Das VFP Objekt freigeben, sofern es fehlerfrei erzeugt werden
	// konnte.
	//-----------------------------------------------------------------
	if( pdisp != NULL ) {
		pdisp->Release();
	}

	//-----------------------------------------------------------------
	// Speicher für den Parameter freigeben
	//-----------------------------------------------------------------
	delete pParam;

	//-----------------------------------------------------------------
	// COM Umgebung aufräumen und Thread beenden
	//-----------------------------------------------------------------
	CoUninitialize();

	return bOK;
}


//===================================================================
// Diese Funktion wird aus VFP Anwendungen aufgerufen, um einen neuen
// Thread zu erzeugen. An den Thread wird eine Zeichenkette überge-
// ben. Zurückgegeben wird die Thread ID und der Handle auf den
// Thread.
//
// Alle Zeichenketten sind Unicode. Sie müssen vor dem Aufruf mit
// STRCONV() konvertiert werden.
//===================================================================
__declspec(dllexport) HANDLE CreateThreadWithString( 
		LPWSTR lpszClass,
		LPWSTR lpszMethod,
		LPWSTR lpszParameter, 
		LPDWORD lpdwThreadId 
	)
{
	//-----------------------------------------------------------------
	// An einen Thread können wir nur einen Parameter übergeben. Daher
	// speichern wir alle Werte in einer Struktur. Diese Struktur 
	// müssen wir dynamisch allokieren, damit der Speicher noch verfüg-
	// bar ist, wenn diese Funktion beendet wurde. Der Speicher wird
	// durch den Thread freigegeben.
	//-----------------------------------------------------------------
	CREATETHREADWITHSTRING *pParam;
	pParam = new CREATETHREADWITHSTRING;
	pParam->strClass = lpszClass;
	pParam->strMethod = lpszMethod;
	pParam->strParameter = lpszParameter;
	
	//-----------------------------------------------------------------
	// Thread erzeugen. Das Laden des COM Objektes passiert im neuen
	// Thread.
	//-----------------------------------------------------------------
	HANDLE hThread;
	DWORD dwThreadID;
	hThread = CreateThread( 
		NULL,	0,CreateObjectWithString, pParam,	0, &dwThreadID
	);
	*lpdwThreadId = dwThreadID;
	
	//-----------------------------------------------------------------
	// Falls der Thread nicht erzeugt werden konnte, müssen wir den
	// Parameter wieder freigeben.
	//-----------------------------------------------------------------
	if( hThread == NULL ) {
		delete pParam;
	}

	return hThread;
}


//===================================================================
// Parameterstruktur für CreateThreadWithObject
//===================================================================
struct CREATETHREADWITHOBJECT {
	CString strClass;
	CString strMethod;
	LPSTREAM pStream;
} ;

DWORD WINAPI CreateThreadWithObject( LPVOID pVoid )
{

	//-----------------------------------------------------------------
	// Vorbereitungen treffen
	//-----------------------------------------------------------------
	CREATETHREADWITHOBJECT *pParam = (CREATETHREADWITHOBJECT *) pVoid;
	BOOL bOK = TRUE;

	// REGFREE ADD >>> Aktivierungskontext für diesen Thread aktivieren
	CActCtxScope actCtx;
	// REGFREE ADD <<<
	
	//-----------------------------------------------------------------
	// Ein neues Apartment anlegen
	//-----------------------------------------------------------------
	if( bOK ) {
		HRESULT hr = CoInitializeEx( NULL, COINIT_APARTMENTTHREADED );
		if( !(hr==S_OK || hr==S_FALSE) )
		{
			return FALSE;
		}
	}

	//-----------------------------------------------------------------
	// Der Stream muss in jedem Fall gelesen werden. Anschließend haben
	// wir eine Objektreferenz.
	//-----------------------------------------------------------------
	IDispatch* pObject = NULL;
	if( bOK ) {
		HRESULT hr = CoGetInterfaceAndReleaseStream( 
			pParam->pStream,
			IID_IDispatch,
			(void **) &pObject
		);
		if( FAILED(hr) ) {
			bOK = FALSE;
		}
	}

	//-----------------------------------------------------------------
	// Als Parameter erhalten wir nur die ProgID. Daher müssen wir nun
	// deren CLSID ermitteln
	//-----------------------------------------------------------------
	CLSID clsidMTDLL;
	if( bOK ) {
		BSTR bstrClass = pParam->strClass.AllocSysString();

		// REGFREE CHANGE >>>------------------------------------------------
		// Bisher: CLSIDFromString(...) (nur "{GUID}")
		// Neu:    Wenn das fehlschlägt, CLSIDFromProgID(...) versuchen.
		//         In Kombination mit aktiviertem ActCtx kann das reg-free
		//         (über DMULT.dll.manifest) funktionieren.
		HRESULT hr = CLSIDFromString( bstrClass, &clsidMTDLL );
		if( FAILED(hr) ) {
			hr = CLSIDFromProgID( bstrClass, &clsidMTDLL );
		}
		// REGFREE CHANGE <<<------------------------------------------------

		SysFreeString( bstrClass );
		if( FAILED(hr) ) {
			bOK = FALSE;
		}
	}

	//-----------------------------------------------------------------
	// Mit der CLSID können wir den Server jetzt laden
	//-----------------------------------------------------------------
	IDispatch *pdisp = NULL;
	if( bOK ) {
		HRESULT hr = CoCreateInstance( 
			clsidMTDLL, NULL, CLSCTX_ALL, IID_IDispatch, (LPVOID*) &pdisp
		);
		if( FAILED(hr) ) {
			pdisp = NULL;
			bOK = FALSE;
		}
	}

	//-----------------------------------------------------------------
	// Jede Methode hat eine eindeutige ID. Diese ID ermitteln wir nun
	// für den übergebenen Methodennamen.
	//-----------------------------------------------------------------
	DISPID dispid;
	if( bOK ) {
		BSTR bstrMethod = pParam->strMethod.AllocSysString();
		HRESULT hr = pdisp->GetIDsOfNames( 
			IID_NULL, &bstrMethod, 1, LOCALE_USER_DEFAULT, &dispid
		);
		SysFreeString( bstrMethod );
		if( FAILED(hr) ) {
			bOK = FALSE;
		};
	}

	//-----------------------------------------------------------------
	// Parameter an COM Server müssen extra aufbereitet werden. 
	// Achtung: Mehrere Parameter werden rückwärts angegeben. 0 ist der
	//          letzte Parameter.
	//-----------------------------------------------------------------
	VARIANTARG varg[1];
	if( bOK ) {
		varg[0].vt = VT_DISPATCH ;
		varg[0].pdispVal = pObject;
	}

	//-----------------------------------------------------------------
	// Mit der DISPID und dem Parameter nun die Methode ausführen.
	//-----------------------------------------------------------------
	if( bOK ) {
		DISPPARAMS dispparms = {varg, NULL, 1, 0};
		HRESULT hr = pdisp->Invoke( 
			dispid, 
			IID_NULL,
			LOCALE_USER_DEFAULT, 
			DISPATCH_METHOD, 
			&dispparms,
			NULL,
			NULL,
			NULL 
		);
		if( FAILED(hr) ) {
			bOK = FALSE;
		}
	}
	
	//-----------------------------------------------------------------
	// Das VFP Objekt freigeben, sofern es fehlerfrei erzeugt werden
	// konnte.
	//-----------------------------------------------------------------
	if( pdisp != NULL ) {
		pdisp->Release();
	}

	//-----------------------------------------------------------------
	// Beim Übergeben des Objektes haben wir den Referenzzähler höht.
	// Dies machen wir nun rückgängig, damit das Objekt freigegeben
	// werden kann. Release() ist das Gegenteil von AddRef().
	//-----------------------------------------------------------------
	if( pObject != NULL ) {
		pObject->Release();
	}

	//-----------------------------------------------------------------
	// Speicher für den Parameter freigeben
	//-----------------------------------------------------------------
	delete pParam;

	//-----------------------------------------------------------------
	// COM Umgebung aufräumen und Thread beenden
	//-----------------------------------------------------------------
	CoUninitialize();

	return bOK;
}


//===================================================================
// Diese Funktion wird aus VFP Anwendungen aufgerufen, um einen neuen
// Thread zu erzeugen. An den Thread wird eine Zeichenkette überge-
// ben. Zurückgegeben wird die Thread ID und der Handle auf den
// Thread.
//
// Alle Zeichenketten sind Unicode. Sie müssen vor dem Aufruf mit
// STRCONV() konvertiert werden.
//===================================================================
__declspec(dllexport) HANDLE CreateThreadWithObject( 
		LPWSTR lpszClass,
		LPWSTR lpszMethod,
		IDispatch *pObject, 
		LPDWORD lpdwThreadId 
	)
{
	//-----------------------------------------------------------------
	// An einen Thread können wir nur einen Parameter übergeben. Daher
	// speichern wir alle Werte in einer Struktur. Diese Struktur 
	// müssen wir dynamisch allokieren, damit der Speicher noch verfüg-
	// bar ist, wenn diese Funktion beendet wurde. Der Speicher wird
	// durch den Thread freigegeben.
	//-----------------------------------------------------------------
	CREATETHREADWITHOBJECT *pParam;
	pParam = new CREATETHREADWITHOBJECT;
	pParam->strClass = lpszClass;
	pParam->strMethod = lpszMethod;

	//-----------------------------------------------------------------
	// Objektreferenzen können nicht direkt weitergeben werden. Statt-
	// dessen müssen wir einen Prozess namens Marshaling anstoßen, 
	// durch den eine Objektreferenz weitergegeben werden kann. Da wir
	// außerdem sicherstellen müssen, dass das Objekt von VFP nicht 
	// freigegeben wird, bevor wir darauf zugreifen konnten, müssen wir
	// noch den Referenzzähler erhöhen.
	//-----------------------------------------------------------------
	pObject->AddRef();
	HRESULT hr = CoMarshalInterThreadInterfaceInStream( 
		IID_IDispatch,
		pObject,
		&(pParam->pStream)
	);
	
	//-----------------------------------------------------------------
	// Thread erzeugen. Das Laden des COM Objektes passiert im neuen
	// Thread.
	//-----------------------------------------------------------------
	HANDLE hThread = NULL;
	if( SUCCEEDED(hr) ) {
		DWORD dwThreadID;
		hThread = CreateThread( 
			NULL,	0,CreateThreadWithObject, pParam,	0, &dwThreadID
		);
		*lpdwThreadId = dwThreadID;
	}
	
	//-----------------------------------------------------------------
	// Falls der Thread nicht erzeugt werden konnte, müssen wir den
	// Parameter wieder freigeben.
	//-----------------------------------------------------------------
	if( SUCCEEDED(hr) && hThread == NULL ) {
		delete pParam;
	}

	return hThread;
}




BOOL APIENTRY DllMain( HANDLE hModule, 
                       DWORD  ul_reason_for_call, 
                       LPVOID lpReserved
					 )
{
	// REGFREE ADD >>> Modulhandle merken (für Activation Context)
	if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
		g_hModule = (HMODULE)hModule;
	}
	// REGFREE ADD <<<

    return TRUE;
}
