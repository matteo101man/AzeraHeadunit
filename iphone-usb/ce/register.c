#include "ce_abi.h"
#include "path.h"
#include "setup.h"
void PhoneRegisterEntry(void){int choice=MessageBoxW(0,W("YES: register the exact iPhone PID.\nNO: remove the lab binding.\nCANCEL: leave unchanged.\n\nUse the internal DiskA3 IPhoneLab copy. Normal testing now uses AzeraIPhoneTest automatically."),W("iPhone lab binding"),3);int ok;
 if(choice!=6&&choice!=7){ExitThread(0);return;}
 ok=lab_setup(choice==7);MessageBoxW(0,ok?W("Operation succeeded. Reconnect the unlocked phone for testing. Reboot after removal."):W("Operation failed. Open AzeraIPhoneTest for the saved setup stage/error."),W("iPhone lab binding"),0);ExitThread(ok?0:1);
}
