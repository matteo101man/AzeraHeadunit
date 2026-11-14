"""Local candidate changes based on the October 13 physical capture.
The frozen baseline and standalone safe-menu sources remain separate.
"""
def replace(s, old, new):
    assert old in s, old[:100]
    return s.replace(old, new)

def client(s):
    s=replace(s,'static U32 bt_contacts_page,bt_contacts_identity;', 'static U32 bt_contacts_page,bt_contacts_identity,bt_contacts_kind;')
    s=replace(s,'Contacts loaded from selected phone\'s saved phonebook.', 'Selected phone saved list loaded. Review before calling.')
    s=replace(s,'Contact belongs to a different phone; refresh contacts.', 'Saved entry belongs to a different phone; refresh the list.')
    s=replace(s,' const W*source=L("\\\\DiskA3\\\\Bluetooth\\\\PBDB.dat"),*snapshot=L("\\\\DiskA3\\\\GMarketRecovery\\\\HomebrewContacts.snapshot.dat");',r'''
 const W*files[4]={L("\\DiskA3\\Bluetooth\\PBDB.dat"),L("\\DiskA3\\Bluetooth\\RCCALL.dat"),L("\\DiskA3\\Bluetooth\\RCRCV.dat"),L("\\DiskA3\\Bluetooth\\RCMISS.dat")};
 const W*tables[4]={L("PBTABLE_"),L("RCCALLTABLE_"),L("RCRCVTABLE_"),L("RCMISSTABLE_")};
 const W*source,*snapshot=L("\\DiskA3\\GMarketRecovery\\HomebrewContacts.snapshot.dat");
 W journal[260],wal[260];U32 kind=bt_contacts_kind;
 if(kind>3)return AB_NOT_READY;source=files[kind];
 controller_copy(controller_copy(journal,source),L("-journal"));controller_copy(controller_copy(wal,source),L("-wal"));''')
    s=s.replace('L("\\\\DiskA3\\\\Bluetooth\\\\PBDB.dat-journal")','journal').replace('L("\\\\DiskA3\\\\Bluetooth\\\\PBDB.dat-wal")','wal')
    s=replace(s,'p=controller_copy(query,L("SELECT DISPLAY_NAME,MOBILE_PHONE,HOME_PHONE,OFFICE_PHONE FROM PBTABLE_"));for(i=0;i<12;i++)*p++=address[i];p=controller_copy(p,L(" ORDER BY DISPLAY_NAME,ENTRY_ID LIMIT 5 OFFSET "));controller_signed_number(p,(int)(bt_contacts_page*4));',r'''
 p=controller_copy(query,kind?L("SELECT COALESCE(NULLIF(NAME,''),PHONE_NUMBER,''),COALESCE(PHONE_NUMBER,''),'','' FROM "):L("SELECT DISPLAY_NAME,MOBILE_PHONE,HOME_PHONE,OFFICE_PHONE FROM "));
 p=controller_copy(p,tables[kind]);for(i=0;i<12;i++)*p++=address[i];
 p=controller_copy(p,kind?L(" ORDER BY OWNER_ID DESC LIMIT 5 OFFSET "):L(" ORDER BY DISPLAY_NAME,ENTRY_ID LIMIT 5 OFFSET "));controller_signed_number(p,(int)(bt_contacts_page*4));''')
    return s

def menu(s):
    s=replace(s,'label(dc,bluetooth_song_text(),231,231,548,25,16,rgb(72,117,171),0);','label(dc,gm_usb_present()?L("USB can interrupt Bluetooth. Test with the drive removed."):L("USB removed: Bluetooth speaker playback can be checked."),231,231,548,25,15,rgb(72,117,171),0);')
    s=replace(s,'L("Song title / artist and play state: unavailable")','L("Speaker playback requires confirmation on the car.")')
    s=replace(s,'bt_menu_page=3;bt_contacts_page=0;bt_contacts_ready=0;', 'bt_menu_page=3;bt_contacts_kind=0;bt_contacts_page=0;bt_contacts_ready=0;')
    s=replace(s,'bluetooth_menu_button(dc,L("Mobile"),524,208+i*39,82,', 'bluetooth_menu_button(dc,bt_contacts_kind?L("Select"):L("Mobile"),524,208+i*39,82,')
    s=replace(s,'  label(dc,bt_owner_thread?L("Reading selected phone contacts..."):bt_contacts_ready&&!bt_contacts_count?L("No saved contacts for this phone."):bluetooth_request_text(),231,377,548,27,14,rgb(29,61,99),0);',r'''
  {static const W*names[4]={L("Contacts"),L("Outgoing"),L("Received"),L("Missed")};for(i=0;i<4;i++)bluetooth_menu_button(dc,names[i],232+i*138,370,130,!bt_owner_thread&&bt_contacts_kind!=(U32)i);}
  if(!bt_contacts_ready||!bt_contacts_count)label(dc,bt_owner_thread?L("Reading saved list..."):bt_contacts_ready?L("No saved entries for this phone."):bluetooth_request_text(),232,208,548,120,17,rgb(29,61,99),0);''')
    s=replace(s,' if(bt_menu_page==3){\n  if(y>=166',r''' if(bt_menu_page==3){
  if(y>=370&&y<408&&x>=232&&x<780&&!bt_owner_thread&&bt_owner_available){U32 kind=(U32)(x-232)/138;if(kind<4){bt_contacts_kind=kind;bt_contacts_page=0;bt_contacts_ready=0;bluetooth_owner_start(BT_OWNER_CONTACTS);}return 1;}
  if(y>=166''')
    return s

def status(s):
    guard=r'''
/* Factory camera takes priority. Call/voice screens may take foreground;
 * do not repeatedly steal it back. Never issue camera/audio commands here. */
static int (*gm_rear_state)(void);static int gm_camera_hidden;
static int gm_priority_blocked(void){
 if(!gm_rear_state)gm_rear_state=(void*)oemexport(GetModuleHandleW(L("LibSystem.dll")),L("lSystemGetRearViewState"));
 if(gm_rear_state&&gm_rear_state()!=0){if(app&&IsWindowVisible(app)){ShowWindow(app,0);gm_camera_hidden=1;logline(L("GMarket yields to factory rear-view camera."));}return 1;}
 if((bt_route_call&&bt_route_call()!=0)||(bt_route_voice&&bt_route_voice()!=0))return 1;
 return 0;
}
'''
    s=guard+s
    s=replace(s,'if(!app||!IsWindow(app))return;front=GetForegroundWindow();','if(!app||!IsWindow(app)||gm_priority_blocked())return;front=GetForegroundWindow();')
    s=replace(s,'  logline(L("OEM radio/sound/clock shot foreground: restoring open Homebrew popup."));','  if(gm_camera_hidden){ShowWindow(app,5);gm_camera_hidden=0;logline(L("Rear-view ended: restoring GMarket over the factory audio screen."));}\n  logline(L("OEM radio/sound/clock shot foreground: restoring open Homebrew popup."));')
    s=replace(s,'SetWindowPos(app,(H)0,0,0,0,0,0x43)', 'SetWindowPos(app,(H)0,-16,0,0,0,0x41)')
    return s
