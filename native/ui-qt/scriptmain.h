//---------------------------------------------------------------------------
// scriptmain.h — FreeSCP called from a shell or a script, see scriptrunner.h: what of it needs the settings of the interface.
//---------------------------------------------------------------------------
#ifndef WINSCP_UIQT_SCRIPTMAIN_H
#define WINSCP_UIQT_SCRIPTMAIN_H
namespace scriptmain
{
bool wanted(int argc, char ** argv);
int run(int argc, char ** argv);
}
#endif
