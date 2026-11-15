/* @PROJECTION_FIXTURE@ */
#include "projection-focus.h"
uint32_t Run(uint32_t op){switch(op){case 150:return cp_projection_focus_pause(&pi_owner,&pi_shared,now);case 151:return cp_projection_focus_release(&pi_owner);case 152:return cp_projection_focus_resume(&pi_owner,&pi_shared,now);case 153:pi_owner.suspended=1;return 0;case 154:pi_shared.cancel_serial=0xfffffffeu;return 0;}return ProjectionRun(op);}
