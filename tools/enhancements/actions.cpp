#include <windows.h>
#include <msiquery.h>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstring>
#include "files.h"
using std::wstring;
static const wchar_t* game=L"SamuraiShodown64.exe";
static const wchar_t* sub=L"SS64-Original-20261220\\";
static const wchar_t* cfg=L"settings.ini";
static wstring prop(MSIHANDLE m,LPCWSTR name) {
 wchar_t b[2048]={};DWORD n=2048;
 return MsiGetPropertyW(m,name,b,&n)==ERROR_SUCCESS?b:L"";
}
static wstring dir(MSIHANDLE m,bool deferred=false){
 wstring p=prop(m,deferred?L"CustomActionData":L"INSTALLFOLDER");
 if(!p.empty() && p.back()!=L'\\')p+=L'\\';
 if(p.size()<4 || p.size()>192 || p[1]!=L':' || p[2]!=L'\\' || p.find(L"..\\")!=wstring::npos)return {};
 return p;
}
static bool exists(const wstring& p){return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES;}
static bool normal(const wstring& p){
 DWORD a=GetFileAttributesW(p.c_str());
 return a!=INVALID_FILE_ATTRIBUTES && !(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_READONLY));
}
static UINT fail(MSIHANDLE m,LPCWSTR s){
 MSIHANDLE r=MsiCreateRecord(0);MsiRecordSetStringW(r,0,s);MsiProcessMessage(m,INSTALLMESSAGE_ERROR,r);MsiCloseHandle(r);
 return ERROR_INSTALL_FAILURE;
}
static bool load(const wstring& f,std::string& s,DWORD cap){
 HANDLE h=CreateFileW(f.c_str(),GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
 if(h==INVALID_HANDLE_VALUE)return false;
 LARGE_INTEGER size;DWORD n=0;
 bool ok=GetFileSizeEx(h,&size) && size.QuadPart>=0 && size.QuadPart<=cap;
 if(ok){s.resize((size_t)size.QuadPart);ok=ReadFile(h,s.data(),(DWORD)s.size(),&n,NULL)&&n==s.size();}
 CloseHandle(h);return ok;
}
static bool writeNew(const wstring& f,const std::string& s){
 HANDLE h=CreateFileW(f.c_str(),GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
 if(h==INVALID_HANDLE_VALUE)return false;
 DWORD n=0;bool ok=WriteFile(h,s.data(),(DWORD)s.size(),&n,NULL)&&n==s.size()&&FlushFileBuffers(h);
 CloseHandle(h);if(!ok)DeleteFileW(f.c_str());return ok;
}
static bool gameExe(const wstring& f){
 std::string b;
 if(!normal(f)||!load(f,b,160*1024*1024)||b.size()<4096||b.substr(0,2)!="MZ")return false;
 return b.find(std::string("Samurai Shodown 64\0",19))!=std::string::npos && b.find("--no-nvram")!=std::string::npos && b.find("sams64")!=std::string::npos;
}
static bool idle(const wstring& f){
 // Scanning a just-installed file may hold a transient sharing lock.
 // Fail immediately on access denied and keep the exclusive-use check.
 const auto deadline=GetTickCount64()+2500;
 for(;;){
  HANDLE h=CreateFileW(f.c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,0,NULL,OPEN_EXISTING,0,NULL);
  if(h!=INVALID_HANDLE_VALUE){CloseHandle(h);return true;}
  DWORD err=GetLastError();
  if((err!=ERROR_SHARING_VIOLATION && err!=ERROR_LOCK_VIOLATION) || GetTickCount64()>=deadline)return false;
  Sleep(100);
 }
}
static const wchar_t* check(wstring p,bool installed){
 if(p.empty())return L"请选择本机有效的游戏文件夹，路径请勿过长。";
 if(!installed && !gameExe(p+game))return L"未找到有效的初代 SamuraiShodown64.exe。请选择原版 Sixty-Four Samurai 的安装文件夹。";
 if(exists(p+game)&&!idle(p+game))return L"无法写入游戏程序，请退出游戏并检查文件夹权限。";
 if(installed && !gameExe(p+sub+game))return L"找不到安装前的程序备份，已停止以保护现有文件。";
 if(!installed && exists(p+L"SS64-Original-20261220"))return L"此目录已有备份。请先检查原有安装与备份，再重试。";
 if(!installed)for(auto k:files)if(exists(p+k)&&(!normal(p+k)||!idle(p+k)))return L"目标文件只读或正被使用。请关闭游戏并检查目录权限。";
 return nullptr;
}
// Only upgrade the registered directory. An unrelated backup must
// never authorize the removal of an installation in a different folder.
static const wchar_t* validateTarget(MSIHANDLE m){
 auto p=dir(m);
 if(!prop(m,L"Installed").empty())return check(p,true);
 if(prop(m,L"WIX_UPGRADE_DETECTED").empty())return check(p,false);
 auto previous=prop(m,L"PREVIOUSDIR");
 if(!previous.empty() && previous.back()!=L'\\')previous+=L'\\';
 if(previous.empty() || _wcsicmp(p.c_str(),previous.c_str())!=0)
  return L"请在已安装增强包的原目录升级。若要换目录，请先卸载旧版增强包。";
 if(auto msg=check(p,true))return msg;
 if(!normal(p+sub+L"created.flag"))return L"原版程序的备份标记缺失，请先检查原安装。";
 if(exists(p+cfg) && (!normal(p+cfg) || !idle(p+cfg)))return L"请确认设置文件可写并关闭游戏。";
 for(auto k:files)if(exists(p+k)&&(!normal(p+k)||!idle(p+k)))return L"目标文件只读或正被使用，请关闭游戏并检查目录权限。";
 return nullptr;
}
#define CA(x) extern "C" __declspec(dllexport) UINT __stdcall x(MSIHANDLE m)
CA(ValidateUI){
 auto path=prop(m,L"GAMEPATH");
 if(!path.empty() && path.back()!=L'\\')path+=L'\\';
 const wchar_t* msg=path.empty()?L"请先选择游戏目录。":nullptr;
 if(!msg && MsiSetTargetPathW(m,L"INSTALLFOLDER",path.c_str())!=ERROR_SUCCESS)msg=L"无效的游戏目录。";
 if(!msg)msg=validateTarget(m);
 MsiSetPropertyW(m,L"PATHERROR",msg?msg:L"");
 return ERROR_SUCCESS;
}
CA(CheckTarget){
 auto msg=validateTarget(m);
 return msg?fail(m,msg):ERROR_SUCCESS;
}
static bool restoreFiles(const wstring& p,bool rollback){
 if(p.empty())return false;
 wstring bk=p+sub;
 if(!exists(bk+L"created.flag"))return rollback;
 for(auto k:files)if(exists(bk+k)){
  if(exists(p+k))return false;
  if(!MoveFileW((bk+k).c_str(),(p+k).c_str()))return false;
 }
 std::string old,now;
 if(load(bk+L"applied.ini",old,1048576)&&load(p+cfg,now,1048576)&&now==old){
  if(exists(bk+cfg)){
   if(!MoveFileExW((bk+cfg).c_str(),(p+cfg).c_str(),MOVEFILE_REPLACE_EXISTING))return false;
  }else if(!DeleteFileW((p+cfg).c_str()))return false;
 }
 // Leave a player's later preferences untouched.
 // Keep pre-install preferences separately if the player later customized them.
 if(exists(bk+cfg)){
  wstring prior=p+L"SS64-settings-before-"+std::to_wstring(GetTickCount64())+L".ini";
  if(!MoveFileW((bk+cfg).c_str(),prior.c_str()))return false;
 }
 DeleteFileW((bk+L"applied.ini").c_str());
 DeleteFileW((bk+L"new.ini").c_str());
 DeleteFileW((bk+L"created.flag").c_str());
 RemoveDirectoryW((p+L"SS64-Original-20261220").c_str());
 return true;
}
CA(Backup){
 auto p=dir(m,true);
 if(auto msg=check(p,false))return fail(m,msg);
 auto bk=p+sub;
 if(!CreateDirectoryW((p+L"SS64-Original-20261220").c_str(),NULL))return fail(m,L"无法创建备份文件夹。");
 if(!writeNew(bk+L"created.flag","SS64 20261220"))return fail(m,L"备份初始化失败。");
 for(auto k:files)if(exists(p+k)&&!MoveFileW((p+k).c_str(),(bk+k).c_str()))return fail(m,L"无法备份已有文件。");
 return ERROR_SUCCESS;
}
CA(UndoBackup){return restoreFiles(dir(m,true),true)?ERROR_SUCCESS:fail(m,L"请从 SS64-Original-20261220 恢复备份。");}
CA(Restore){return restoreFiles(dir(m,true),false)?ERROR_SUCCESS:fail(m,L"请检查 SS64-Original-20261220 中的备份。");}
CA(Configure){
 auto p=dir(m,true);if(p.empty())return ERROR_INSTALL_FAILURE;
 if(!gameExe(p+game))return fail(m,L"增强版主程序安装失败。");
 for(auto k:files)if(!normal(p+k))return fail(m,L"增强资源安装不完整。");
 const auto bk=p+sub;
 std::string a;
 bool had=exists(p+cfg);
 if(had && (!normal(p+cfg)||!load(p+cfg,a,1000000)))return fail(m,L"无法读取现有设置。");
 std::vector<std::string> keys;
 std::istringstream input(a);
 for(std::string s;std::getline(input,s);){
  auto k=s.substr(0,s.find('='));
  k.erase(std::remove_if(k.begin(),k.end(),[](char ch){return ch==' '||ch=='\t';}),k.end());
  keys.push_back(k);
 }
 std::string add;
 for(auto k:{"hd_characters","haoh_d3","enhanced_stages","hd_stages","stage_lighting","stage_air","stage_effects","enhanced_visual_effects","sogetsu_water_replacement","supers_236bc","fights_60fps","menu_language"})
  if(std::find(keys.begin(),keys.end(),k)==keys.end())add+=std::string(k)+(std::strcmp(k,"menu_language")==0?" = 0\r\n":" = 1\r\n");
 if(add.empty())return ERROR_SUCCESS;
 if(had&&!CopyFileW((p+cfg).c_str(),(bk+cfg).c_str(),TRUE))return fail(m,L"无法备份设置。");
 if(!a.empty()&&a.back()!='\n')a+="\r\n";
 a+=add;
 if(!writeNew(bk+L"applied.ini",a)||!writeNew(bk+L"new.ini",a)||
    !MoveFileExW((bk+L"new.ini").c_str(),(p+cfg).c_str(),MOVEFILE_REPLACE_EXISTING))
  return fail(m,L"无法写入增强设置。");
 return ERROR_SUCCESS;
}
#include <shlobj.h>
static int CALLBACK setInitialFolder(HWND h,UINT msg,LPARAM,LPARAM data){
 if(msg==BFFM_INITIALIZED)SendMessageW(h,BFFM_SETSELECTIONW,TRUE,data);
 return 0;
}
CA(Browse){
 auto from=prop(m,L"GAMEPATH");BROWSEINFOW bi={};
 bi.hwndOwner=GetActiveWindow();bi.lpszTitle=L"选择含有 SamuraiShodown64.exe 的游戏安装目录";
 bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE|BIF_EDITBOX;
 bi.lpfn=setInitialFolder;bi.lParam=(LPARAM)from.c_str();
 HRESULT hr=OleInitialize(nullptr);
 auto id=SHBrowseForFolderW(&bi);
 if(id){
  wchar_t s[MAX_PATH]={};
  if(SHGetPathFromIDListW(id,s))MsiSetPropertyW(m,L"GAMEPATH",s);
  CoTaskMemFree(id);
 }
 if(SUCCEEDED(hr))OleUninitialize();
 return ERROR_SUCCESS;
}
