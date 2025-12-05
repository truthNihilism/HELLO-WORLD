#include "shell.h"
#include "task.h"
 

EX_DECLARE_SHCMD(version);
EX_DECLARE_SHCMD(dbcsig);
EX_DECLARE_SHCMD(dbcinf);
EX_DECLARE_SHCMD(dbcset);
EX_DECLARE_SHCMD(dbcuf);

EX_DECLARE_SHCMD(FWversion);
EX_DECLARE_SHCMD(funconfig_dump);
EX_DECLARE_SHCMD(gl20_dbc_test);
EX_DECLARE_SHCMD(setbarcode);
EX_DECLARE_SHCMD(gl20gettsp);
EX_DECLARE_SHCMD(gl20clrcache);
EX_DECLARE_SHCMD(gl20dumpcache);
EX_DECLARE_SHCMD(gl20_notifi_test);
EX_DECLARE_SHCMD(gl20stat);
EX_DECLARE_SHCMD(gl20_suspend_set);
EX_DECLARE_SHCMD(gl20_mqtt_dbg);
// EX_DECLARE_SHCMD(tspnslookup);
EX_DECLARE_SHCMD(gl20_selfdiag_test);
EX_DECLARE_SHCMD(trigger_status_test);
EX_DECLARE_SHCMD(gl20_trip_test);
EX_DECLARE_SHCMD(gl20_xcall_set);
EX_DECLARE_SHCMD(digital_key_test);
EX_DECLARE_SHCMD(digital_key_upgrade);
EX_DECLARE_SHCMD(xpccall);
EX_DECLARE_SHCMD(carlock);
EX_DECLARE_SHCMD(excandumpcache);
EX_DECLARE_SHCMD(excan_suspend_set);
EX_DECLARE_SHCMD(excan_file_upload);
EX_DECLARE_SHCMD(excan_file_dump);
EX_DECLARE_SHCMD(excan_file_zip);
EX_DECLARE_SHCMD(excancfg);
EX_DECLARE_SHCMD(PKIP10);
EX_DECLARE_SHCMD(certstatus);
EX_DECLARE_SHCMD(setcertst);
EX_DECLARE_SHCMD(pkicerttrig);
EX_DECLARE_SHCMD(clear_cannst);
EX_DECLARE_SHCMD(certfilemd5);
EX_DECLARE_SHCMD(rmtdiag);
EX_DECLARE_SHCMD(ftpgetlog);
EX_DECLARE_SHCMD(speevent);
// EX_DECLARE_SHCMD(gl20rmtdiag);
// EX_DECLARE_SHCMD(rmtdiagver);
// EX_DECLARE_SHCMD(ecunumber);
EX_DECLARE_SHCMD(icurl_get);
EX_DECLARE_SHCMD(icurl_put);

EX_DECLARE_SHCMD(rmtctl_get_result);
EX_DECLARE_SHCMD(rmtctl_xpc_test);
EX_DECLARE_SHCMD(schedulechr_dump);
EX_DECLARE_SHCMD(scheduleChr_cancel);
EX_DECLARE_SHCMD(schedule_dump);
EX_DECLARE_SHCMD(scheduleCar_cancel);
EX_DECLARE_SHCMD(tspnslookup);
EX_DECLARE_SHCMD(lifetime);
EX_DECLARE_SHCMD(odxtest);
EX_DECLARE_SHCMD(gl20_inspection_test);
EX_DECLARE_SHCMD(otacansnd);
EX_DECLARE_SHCMD(tts);
EX_DECLARE_SHCMD(gl20showtime);
EX_DECLARE_SHCMD(svtdumpst);
EX_DECLARE_SHCMD(svtclrcache);
EX_DECLARE_SHCMD(svtdumpcache);
EX_DECLARE_SHCMD(testvsoc);
EX_DECLARE_SHCMD(idpstest);
EX_DECLARE_SHCMD(pkisavefailed);
EX_DECLARE_SHCMD(ftstat);
EX_DECLARE_SHCMD(ftsetaddr);
EX_DECLARE_SHCMD(versions);
EX_DECLARE_SHCMD(ftptest);
EX_DECLARE_SHCMD(dumpcfg);
EX_DECLARE_SHCMD(dumppki);
EX_DECLARE_SHCMD(socklist);
EX_DECLARE_SHCMD(testcert);
EX_DECLARE_SHCMD(dumpg5cfg);
EX_DECLARE_SHCMD(gbtestwarn);
EX_DECLARE_SHCMD(dumpgb);
EX_DECLARE_SHCMD(gbsetintv);
EX_DECLARE_SHCMD(showtime);
EX_DECLARE_SHCMD(ftpxmltest);
EX_DECLARE_SHCMD(fotaupg);
EX_DECLARE_SHCMD(fotagetinfo);
EX_DECLARE_SHCMD(fotapost);
EX_DECLARE_SHCMD(fotacansend);
EX_DECLARE_SHCMD(fotasettimer);
EX_DECLARE_SHCMD(fotawakecar);
EX_DECLARE_SHCMD(fotasetsleep);
EX_DECLARE_SHCMD(fotasetmode);
EX_DECLARE_SHCMD(fotasettmout);
EX_DECLARE_SHCMD(fotagetsigst);
EX_DECLARE_SHCMD(fotagetiface);
EX_DECLARE_SHCMD(fotacmac);
EX_DECLARE_SHCMD(fotasetsigst);
EX_DECLARE_SHCMD(ctrl_cmd_test);
EX_DECLARE_SHCMD(ft_shell_setvin);
EX_DECLARE_SHCMD(rdstest);
EX_DECLARE_SHCMD(rdsauthtest);

EX_DECLARE_SHCMD(ftsuspend);
EX_DECLARE_SHCMD(gbsuspend);
EX_DECLARE_SHCMD(ftlogset);
EX_DECLARE_SHCMD(drb);
EX_DECLARE_SHCMD(fda);
EX_DECLARE_SHCMD(dm1);
EX_DECLARE_SHCMD(showbatt);
EX_DECLARE_SHCMD(ccs);


/* carlock function shell list*/
EX_DECLARE_SHCMD(ftsetlockstate);
EX_DECLARE_SHCMD(ftsetunlflag);
EX_DECLARE_SHCMD(ftcreatemkey);
EX_DECLARE_SHCMD(ftsetemrtm);
EX_DECLARE_SHCMD(ftemlocktest);
EX_DECLARE_SHCMD(ftemsetbrake);
EX_DECLARE_SHCMD(ftemsetacc);
/* carlock function shell end*/
#if G6_INSPECTION_CERT
EX_DECLARE_SHCMD(sm2sign);
#endif
EX_DECLARE_SHCMD(adaptshow);
#ifdef FOTON_GB32960_INSPECTION
EX_DECLARE_SHCMD(errtrig);
EX_DECLARE_SHCMD(clrcache);
EX_DECLARE_SHCMD(dumpcache);
EX_DECLARE_SHCMD(gbsetintv);
EX_DECLARE_SHCMD(gbdatasave);
EX_DECLARE_SHCMD(gbdump);
EX_DECLARE_SHCMD(gbst);
EX_DECLARE_SHCMD(gbsetvin);
EX_DECLARE_SHCMD(gbsetaddr);
EX_DECLARE_SHCMD(gbsetbatcode);
EX_DECLARE_SHCMD(gbsuspend);
EX_DECLARE_SHCMD(gbresume);
EX_DECLARE_SHCMD(gbsetversion);
EX_DECLARE_SHCMD(gbcanact);
EX_DECLARE_SHCMD(cachesize);
EX_DECLARE_SHCMD(gbcachesize);
#endif 
EX_DECLARE_SHCMD(dumpse);
EX_DECLARE_SHCMD(ftsetaddr);
EX_DECLARE_SHCMD(gb32960setaddr);
EX_DECLARE_SHCMD(gb0setaddr);
EX_DECLARE_SHCMD(gb1setaddr);

static int init_shcmd(void)
{
    /* sys */
    init_shell((shcmd_t *)SHCMD_NODE(version),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(task),2);

    /* dbc */
    sh_regcmd((shcmd_t *)SHCMD_NODE(dbcsig),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(dbcinf),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(dbcuf),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(dbcset),1);

    /* tsp */
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftstat),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftsetaddr),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(versions),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(dumpcfg),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(dumppki),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(socklist),1);   
    sh_regcmd((shcmd_t *)SHCMD_NODE(testcert),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(showtime),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftsuspend),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftlogset),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(showbatt),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ctrl_cmd_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(rmtctl_xpc_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ft_shell_setvin),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(rmtctl_get_result),1);
#ifdef FOTON_DM1
    sh_regcmd((shcmd_t *)SHCMD_NODE(dm1),1);
#endif
#if G6_INSPECTION_CERT
    sh_regcmd((shcmd_t *)SHCMD_NODE(sm2sign),1);
#endif
 
    /* test */
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftptest),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(ftpxmltest),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotaupg),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotagetinfo),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotapost),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotacansend),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotasettimer),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotawakecar),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotasetsleep),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotasetmode),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotasettmout),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotagetsigst),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotagetiface),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotacmac),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(fotasetsigst),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(rdstest),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(rdsauthtest),1);
    
    /* carlock function shell list*/
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftsetlockstate),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftsetunlflag),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftcreatemkey),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftsetemrtm),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftemlocktest),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftemsetbrake),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftemsetacc),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(dumpse),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftsetaddr),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gb32960setaddr),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gb0setaddr),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gb1setaddr),1);
    /* carlock function shell end*/
#ifdef FOTON_GB32960_INSPECTION
    sh_regcmd((shcmd_t *)SHCMD_NODE(errtrig),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(clrcache),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(dumpcache),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbsetintv),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbdatasave),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbdump),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbst),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbsetvin),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbsetaddr),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbsetbatcode),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbsuspend),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbresume),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbsetversion),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbcanact),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(cachesize),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbcachesize),1);
#endif 
    sh_regcmd((shcmd_t *)SHCMD_NODE(adaptshow),1);
#ifdef FOTON_DRIVE_BEHAVIOR
    sh_regcmd((shcmd_t *)SHCMD_NODE(drb),1);
#endif

#ifdef FOTON_FULLDATA_ACQ
    sh_regcmd((shcmd_t *)SHCMD_NODE(fda),1);
#endif

#ifdef FOTON_CCS
    sh_regcmd((shcmd_t *)SHCMD_NODE(ccs),1);
#endif

#ifdef FOTON_POWERON_DIAG    
    sh_regcmd((shcmd_t *)SHCMD_NODE(rmtdiag),1);
#endif
#ifdef FOTON_G5_CHECK
    sh_regcmd((shcmd_t *)SHCMD_NODE(dumpg5cfg),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbtestwarn),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(dumpgb),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gbsetintv),1);
#endif
    sh_regcmd((shcmd_t *)SHCMD_NODE(ftpgetlog),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(speevent),1);
#if 0
    sh_regcmd((shcmd_t *)SHCMD_NODE(otacansnd),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(FWversion),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(funconfig_dump),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20_dbc_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(setbarcode),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20gettsp),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20clrcache),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20dumpcache),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20_notifi_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20stat),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20_suspend_set),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20_mqtt_dbg),1);
    // sh_regcmd((shcmd_t *)SHCMD_NODE(tspnslookup),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20_selfdiag_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(trigger_status_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20_trip_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20_xcall_set),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(digital_key_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(digital_key_upgrade),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(xpccall),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(carlock),1);
   // sh_regcmd((shcmd_t *)SHCMD_NODE(excandumpcache),1);
   // sh_regcmd((shcmd_t *)SHCMD_NODE(excan_suspend_set),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(excan_file_upload),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(excan_file_dump),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(excan_file_zip),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(excancfg),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(PKIP10),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(certstatus),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(setcertst),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(pkicerttrig),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(clear_cannst),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(certfilemd5),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(rmtdiag),1);

    sh_regcmd((shcmd_t *)SHCMD_NODE(icurl_get),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(icurl_put),1);
    // sh_regcmd((shcmd_t *)SHCMD_NODE(gl20rmtdiag),1);
    // sh_regcmd((shcmd_t *)SHCMD_NODE(rmtdiagver),1);
    // sh_regcmd((shcmd_t *)SHCMD_NODE(ecunumber),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(rmtctl_get_result),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(rmtctl_test),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(schedulechr_dump),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(scheduleChr_cancel),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(schedule_dump),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(scheduleCar_cancel),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(tspnslookup),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(lifetime),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(odxtest),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(gl20_inspection_test),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(testvsoc),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(tts),1);
    sh_regcmd((shcmd_t *)SHCMD_NODE(idpstest),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(gl20showtime),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(svtdumpst),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(svtclrcache),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(svtdumpcache),1);
	sh_regcmd((shcmd_t *)SHCMD_NODE(pkisavefailed),1);
#endif

    return 0;
}

DECLARE_INIT(shcmd);


