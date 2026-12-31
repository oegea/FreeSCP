//---------------------------------------------------------------------------
// helppages.h - which page of WinSCP's documentation belongs to which dialog (no Qt, no engine): the HelpKeyword of its form in
// source/forms/*.dfm, or the HELP_... of source/resource/HelpWin.h where WinSCP makes the dialog in code.
//
// WinSCP adds its version and the language to the address (ShowHelp in Tools.cpp). Here the address is the page and nothing else: it says
// nothing about the user, the computer or the session.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_HELPPAGES_H
#define WINSCP_UIQT_HELPPAGES_H

#include <cstring>
#include <string>

namespace helppages
{
struct Page { const char * dialog, * page, * keyword; };       // dialog: the name execDialog() gets. page: of one with pages (NavPages), nullptr = any other
inline constexpr Page kPages[] = {
  { "login", nullptr, "ui_login" }, { "authprompt", nullptr, "ui_authenticate" }, { "savesite", nullptr, "ui_login_save" }, { "importsites", nullptr, "ui_import" },
  { "workspace", nullptr, "ui_save_workspace" }, { "masterprompt", nullptr, "ui_master_password" }, { "masterpassword", nullptr, "ui_master_password_change" },
  { "copy", nullptr, "ui_copy" }, { "transfersettings", nullptr, "ui_transfer_custom" }, { "transferpreset", nullptr, "ui_transfer_preset" }, { "editmask", nullptr, "ui_editmask" },
  { "synchronize", nullptr, "ui_synchronize" }, { "checklist", nullptr, "ui_synchronize_checklist" }, { "keepuptodate", nullptr, "ui_keepuptodate" },
  { "properties", nullptr, "ui_properties" }, { "createfolder", nullptr, "ui_create_directory" }, { "createfile", nullptr, "task_edit" }, { "link", nullptr, "ui_symlink" }, { "editlink", nullptr, "ui_symlink" },
  { "duplicate", nullptr, "ui_duplicate" }, { "moveto", nullptr, "task_move_duplicate" }, { "select", nullptr, "ui_select" }, { "unselect", nullptr, "ui_select" }, { "filter", nullptr, "ui_filter" }, { "findfiles", nullptr, "ui_find" },
  { "opendir", nullptr, "ui_opendir" }, { "profiles", nullptr, "ui_locationprofile" }, { "customcommand", nullptr, "ui_customcommand" }, { "commandparams", nullptr, "custom_command" },
  { "console", nullptr, "ui_console" }, { "sessioninfo", nullptr, "ui_fsinfo" }, { "generateurl", nullptr, "ui_generateurl" }, { "editorpref", nullptr, "ui_editor_preferences" },
  { "editwith", nullptr, "ui_editor_preferences" }, { "filecolor", nullptr, "ui_file_color" },
  // Preferences.dfm
  { "preferences", "Environment", "ui_pref_environment" }, { "preferences", "Interface", "ui_pref_interface" }, { "preferences", "Window", "ui_pref_window" }, { "preferences", "Commander", "ui_pref_commander" },
  { "preferences", "Explorer", "ui_pref_explorer" }, { "preferences", "Panels", "ui_pref_panels" }, { "preferences", "File colors", "ui_pref_file_colors" }, { "preferences", "Remote", "ui_pref_panels_remote" },
  { "preferences", "Local", "ui_pref_panels_local" }, { "preferences", "Editors", "ui_pref_editor" }, { "preferences", "Internal editor", "ui_pref_editor_internal" }, { "preferences", "Transfer", "ui_pref_transfer" },
  { "preferences", "Drag & Drop", "ui_pref_dragdrop" }, { "preferences", "Background", "ui_pref_background" }, { "preferences", "Endurance", "ui_pref_resume" }, { "preferences", "Network", "ui_pref_network" },
  { "preferences", "Security", "ui_pref_security" }, { "preferences", "Logging", "ui_pref_logging" }, { "preferences", "Integration", "ui_pref_integration" }, { "preferences", "Applications", "ui_pref_integration_app" },
  { "preferences", "Commands", "ui_pref_commands" }, { "preferences", "Storage", "ui_pref_storage" }, { "preferences", "Updates", "ui_pref_updates" }, { "preferences", nullptr, "ui_preferences" },
  // SiteAdvanced.dfm
  { "advanced", "Environment", "ui_login_environment" }, { "advanced", "Directories", "ui_login_directories" }, { "advanced", "Recycle bin", "ui_login_recycle_bin" }, { "advanced", "Encryption", "ui_login_encryption" },
  { "advanced", "SFTP", "ui_login_sftp" }, { "advanced", "Shell", "ui_login_scp" }, { "advanced", "SCP/Shell", "ui_login_scp" }, { "advanced", "FTP", "ui_login_ftp" }, { "advanced", "S3", "ui_login_s3" },
  { "advanced", "WebDAV", "ui_login_webdav" }, { "advanced", "Connection", "ui_login_connection" }, { "advanced", "Proxy", "ui_login_proxy" }, { "advanced", "Tunnel", "ui_login_tunnel" }, { "advanced", "TLS/SSL", "ui_login_tls" },
  { "advanced", "SSH", "ui_login_ssh" }, { "advanced", "Key exchange", "ui_login_kex" }, { "advanced", "Authentication", "ui_login_authentication" }, { "advanced", "Bugs", "ui_login_bugs" }, { "advanced", "Note", "ui_login_note" },
  { "advanced", nullptr, "ui_login_advanced" },
};

// The address for this dialog, on this page of it. "" = WinSCP has no such dialog, and there is no Help button.
inline std::string url(const std::string & dialog, const std::string & page = std::string())
{
  for (const Page & p : kPages) if (dialog == p.dialog && (p.page == nullptr || page == p.page)) return std::string("https://winscp.net/eng/docs/") + p.keyword;
  return std::string();
}
}

#endif
