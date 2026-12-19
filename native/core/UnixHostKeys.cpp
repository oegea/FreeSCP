//---------------------------------------------------------------------------
// UnixHostKeys.cpp - PuTTY's host key cache on the native port.
//
// On Windows, PuTTY's store_host_key() / retrieve_host_key() (windows/storage.c, MPEXT variant)
// write the registry, which WinSCP redirects to its own configuration storage: the SshHostKeys
// key (the [SshHostKeys] section of WinSCP.ini), values named "<keytype>@<port>:<host>". The Unix
// storage layer of the port has no registry, so these two functions are implemented here, straight
// on the storage that TSecureShell::RetrieveHostKey / StoreHostKey select (PuttyStorage) - the same
// place and format as WinSCP, so a key accepted once is checked on every later connection.
//
// retrieve_host_key() returns 0 when a key is stored (copied to Key) and 1 when there is none: the
// convention TSecureShell::RetrieveHostKey relies on.
//---------------------------------------------------------------------------
#include <CorePCH.h>
#pragma hdrstop

#include "PuttyIntf.h"
#include "Configuration.h"
#include <cstring>
//---------------------------------------------------------------------------
static UnicodeString HostKeyValueName(const char * HostName, int Port, const char * KeyType)
{
  // as hostkey_regname() of windows/storage.c
  strbuf * Buf = strbuf_new();
  put_fmt(Buf, "%s@%d:", KeyType, Port);
  escape_registry_key(HostName, Buf);
  UnicodeString Result = UnicodeString(UTF8String(Buf->s));
  strbuf_free(Buf);
  return Result;
}
//---------------------------------------------------------------------------
extern "C" int retrieve_host_key(const char * HostName, int Port, const char * KeyType, char * Key, int MaxLen)
{
  if (MaxLen > 0)
  {
    Key[0] = '\0';
  }
  int Result = 1;
  // Set only inside TSecureShell::RetrieveHostKey (under PuttyStorageSection); nothing else may
  // read the cache.
  THierarchicalStorage * Storage = PuttyStorage;
  if ((Storage != NULL) && (MaxLen > 0) &&
      Storage->OpenSubKey(Configuration->SshHostKeysSubKey, false))
  {
    UnicodeString Name = HostKeyValueName(HostName, Port, KeyType);
    if (Storage->ValueExists(Name))
    {
      AnsiString Value = AnsiString(Storage->ReadStringRaw(Name, UnicodeString()));
      if (!Value.IsEmpty() && (Value.Length() < MaxLen))
      {
        memcpy(Key, Value.c_str(), Value.Length() + 1);
        Result = 0;
      }
    }
    Storage->CloseSubKey();
  }
  return Result;
}
//---------------------------------------------------------------------------
extern "C" void store_host_key(Seat *, const char * HostName, int Port, const char * KeyType, const char * Key)
{
  THierarchicalStorage * Storage = PuttyStorage;   // set by TSecureShell::StoreHostKey, which flushes it
  if ((Storage != NULL) && Storage->OpenSubKey(Configuration->SshHostKeysSubKey, true))
  {
    Storage->WriteStringRaw(HostKeyValueName(HostName, Port, KeyType), UnicodeString(Key));
    Storage->CloseSubKey();
  }
}
//---------------------------------------------------------------------------
