/* Isolated dialog probe. This never discovers or touches the OEM instance.
 * Caller must supply a separately created, privately owned CNC developer.
 * It does not initialize a model, capture audio, send vehicle IPC, or fake wake.
 */
typedef unsigned long U32;
typedef struct {
 int (*reset)(void *);
 int (*add)(void *, const char *, const char **, U32);
 int (*commit)(void *);
 int (*create_dialog)(void *, const char *, void **);
 int (*run)(void *);
 int (*create_result)(void *, void **);
 int (*choice)(void *, const char **);
 int (*slot)(void *, const char *, const char ***, U32 *);
 int (*close_result)(void **);
 int (*close_dialog)(void **);
} NuanceAPI;
/* Return 1 for an actual engine-result candidate matching this slot and phrase;
 * caller must additionally validate engine rejection against negative audio.
 * A closed-slot result alone is not validated wake detection.
 * return 0 for any other recognition, or negative stage on API failure.
 * The run callback is blocking: invoke on an isolated bounded worker only.
 */
static int equal(const char *a,const char *b) {
 U32 n=0;if(!a||!b)return 0;
 while(n<128) { if(a[n]!=b[n])return 0;if(!a[n])return 1;n++; }return 0;
}
int NuanceProbeDialog(const NuanceAPI *api,void *private_cnc,U32 private_owner_verified) {
 void *dialog=0,*result=0;const char *choice=0;const char **values=0;
 U32 count=0;int rc=0,stage=0;const char *words[2];
 if(!api||!private_cnc||private_owner_verified!=1)return -1;
 if(!api->reset||!api->add||!api->commit||!api->create_dialog||!api->run||
 !api->create_result||!api->choice||!api->slot||!api->close_result||!api->close_dialog)return -1;
 words[0]="hey jarvis";words[1]="HEY JARVIS";
 if(api->reset(private_cnc)){stage=-2;goto done;}
 if(api->add(private_cnc,"s.line_userselection",words,2)){stage=-3;goto done;}
 if(api->commit(private_cnc)){stage=-4;goto done;}
 if(api->create_dialog(private_cnc,"LineSelUser",&dialog)||!dialog){stage=-5;goto done;}
 if(api->run(dialog)){stage=-6;goto done;}
 if(api->create_result(dialog,&result)||!result){stage=-7;goto done;}
 if(api->choice(result,&choice)){stage=-8;goto done;}
 if(!equal(choice,">s.line_userselection<"))goto done;
 if(api->slot(result,"s.line_userselection",&values,&count)){stage=-9;goto done;}
 if(count!=1||!values||!values[0])goto done;
 if(equal(values[0],words[0])||equal(values[0],words[1]))rc=1;
 done:
 if(result) { if(api->close_result(&result)&&!stage)stage=-10; }
 if(dialog) { if(api->close_dialog(&dialog)&&!stage)stage=-11; }
 return stage?stage:rc;
}
