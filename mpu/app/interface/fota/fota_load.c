#include <ctype.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "log.h"
#include "fota.h"
#include "file.h"
#include "xml.h"
#include "fota_foton.h"
#include "fota_log.h"
#include "fota_upgst_dat.h"
#include "diag.h"
#include "dev.h"

#define MAX(a, b)           ((a) > (b) ? (a) : (b))
#define XML_FOTA_FILE       "/fota_info.xml"
//#define XML_BUS_FILE        "/mnt/sdcard/fota/bus_info.xml"

static int fota_load_ecu_info(xml_node_t *node, ecu_inf_t *ecu)
{
    char *p;
    
    if ((p = xml_get_sub_value(node, "name")) == NULL)
    {
        fota_error("can't find name of ECU");
        return -1;
    }

    if (strlen(p) >= FOTA_MAX_ECUNAME)
    {
        fota_error("ECU name \"%s\"is too long(max %d)", p, FOTA_MAX_ECUNAME);
        return -1;
    }

    strcpy(ecu->name, p);

    if ((p = xml_get_sub_value(node, "physicalid")) == NULL ||
        sscanf(p, "%x", (unsigned int*)&ecu->pid) != 1)
    {
        fota_error("can't find physical-id of ECU");
        return -1;
    }

    if ((p = xml_get_sub_value(node, "responseid")) == NULL ||
        sscanf(p, "%x", (unsigned int*)&ecu->rid) != 1)
    {
        fota_error("can't find response-id of ECU");
        return -1;
    }

    return 0;

}

static int fota_load_bus_info(xml_node_t *node, bus_inf_t *bus)
{
    xml_node_t *node_lst[FOTA_MAX_ECU];
    char *p;
    int node_cnt, i;
    
    if ((p = xml_get_sub_value(node, "port")) == NULL ||
        sscanf(p, "%d", &bus->port) != 1)
    {
        fota_error("can't find port of bus");
        return -1;
    }
    
    if ((p = xml_get_sub_value(node, "baudrate")) == NULL ||
        sscanf(p, "%d", &bus->baud) != 1)
    {
        fota_error("can't find baud rate of bus");
        return -1;
    }

    if ((p = xml_get_sub_value(node, "functionid")) == NULL ||
        sscanf(p, "%x", (unsigned int*)&bus->fid) != 1)
    {
        fota_error("can't find function-id of bus");
        return -1;
    }

    node_cnt = xml_get_sub_node_lst(node, "ecu", node_lst, FOTA_MAX_ECU);

    if (node_cnt > FOTA_MAX_ECU)
    {
        fota_error("too many ECU(max %d) in bus", FOTA_MAX_ECU);
        return -1;
    }

    if (node_cnt <= 0)
    {
        fota_error("no ECU in bus");
        return -1;
    }

    for (i = 0; i < node_cnt; i++)
    {
        if (fota_load_ecu_info(node_lst[i], bus->ecu + i) != 0)
        {
            fota_error("load ECU %d information fail", i + 1);
            return -1;
        }
    }
    
    return 0;
}


int fota_load_bus_file(unsigned int filetype, char *fpath, bus_inf_t *bus)
{
    xml_t *xml;
    xml_node_t *node, *node_lst[FOTA_MAX_BUS];
    int node_cnt, i;
    int ret = 0;
    char path[128];
    memset(path,0,sizeof(path));
    if(filetype == XML_BUS_FILE_INTER){
        strcpy(path,XML_BACK_BUS_FILE);
    }
    else if(filetype == XML_BUS_FILE_CFG){
        strcpy(path,XML_BACK_CFG_BUS_FILE);
    }
    else{
        fota_error("file type error %d", filetype);
        return(-1);
    }
    if ((xml = xml_load(fpath)) == NULL)
    {
        fota_error("load bus information file \"%s\" fail", fpath);
        if(file_exists(path))
        {
            ret = file_copy(path, fpath);
            fota_info("fota copy backup to current %s", ret ? "failed" : "succeed");
            if ((xml = xml_load(fpath)) == NULL)
            {
                fota_error("load bus information file \"%s\" fail", fpath);
                if ((xml = xml_load(path)) == NULL)
                {
                    fota_error("load backup bus information file \"%s\" fail", fpath);
                    return -1;
                }
            }
        }
        else
        {
            return -1;
        }        
    }
    else
    {
        if (DIAG_EMMC_OK != get_emmc_status())
        {
            fota_error("sdcard load failed!"); 
        }
        else
        {
            ret = file_copy(fpath, path);
            fota_info("fota bus info file backup %s", ret ? "failed" : "succeed");
        }
    }

    if(fpath)
    {
        fota_info("xml bus information is %s", fpath);
    }
    if ((node = xml_get_node(xml, "businfo")) == NULL)
    {
        fota_error("can't find bus information in \"%s\"", fpath);
        xml_free(xml);
        return -1;
    }

    if(bus == NULL)
    {
        fota_info("bus info is null");
        xml_free(xml);
        return -2;  //not load only check xml file
    }

    node_cnt = xml_get_sub_node_lst(node, "bus", node_lst, FOTA_MAX_BUS);

    if (node_cnt <= 0)
    {
        fota_error("can't find bus in \"%s\"", fpath);
        xml_free(xml);
        return -1;
    }

    if (node_cnt > FOTA_MAX_BUS)
    {
        fota_error("too many bus(max %d) in \"%s\"", FOTA_MAX_BUS, fpath);
        xml_free(xml);
        return -1;
    }

    for (i = 0; i < node_cnt; i++)
    {
        if (fota_load_bus_info(node_lst[i], bus + i) != 0)
        {
            fota_error("load bus %d fail", i + 1);
            xml_free(xml);
            return -1;
        }
        //fota_info("bus %d: %d, %d, %x", i + 1, bus[i].port, bus[i].baud, bus[i].fid);
    }

    xml_free(xml);
    return 0;
}

int fota_load_fota_ecu_info(xml_node_t *node, item_info_t *ecu)
{
    char *p;

    if ((p = xml_get_sub_value(node, "physicalId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->pid) != 1)
    {
        fota_error("can't find physicalId of ECU");
        return -1;
    }

    if ((p = xml_get_sub_value(node, "replyId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->rid) != 1)
    {
        fota_error("can't find replyId of ECU");
        return -1;
    }

    if ((p = xml_get_sub_value(node, "functionAddressId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->fid) != 1)
    {
        fota_error("can't find functionAddressId of ECU");
        return -1;
    }

    if(dev_get_part_no() == L179400000092)
    {
        ecu->port = 2;
    }
    else
    {
        if ((p = xml_get_sub_value(node, "usesCanChannel")) == NULL ||
            sscanf(p, "%d", (unsigned int *)&ecu->port) != 1)
        {
            fota_error("can't find usesCanChannel of ECU");
            return -1;
        }
    }

    if ((p = xml_get_sub_value(node, "partNumberId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->partno_did) != 1)
    {
        fota_error("can't find partNumberId of ECU");
    }

    if ((p = xml_get_sub_value(node, "ecuNameId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->name_did) != 1)
    {
        fota_error("can't find ecuNameId of ECU");
    }

    if ((p = xml_get_sub_value(node, "supplierId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->supply_did) != 1)
    {
        fota_error("can't find supplierId of ECU");
    }

    if ((p = xml_get_sub_value(node, "hardwareVersionId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->system_hw_did) != 1)
    {
        fota_error("can't find hardwareVersionId of ECU");
    }

    if ((p = xml_get_sub_value(node, "softwareVersionId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->system_sw_did) != 1)
    {
        fota_error("can't find softwareVersionId of ECU");
    }

    if ((p = xml_get_sub_value(node, "vendorHardwareId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->vendor_hw_did) != 1)
    {
        fota_error("can't find vendorHardwareId of ECU");
    }

    if ((p = xml_get_sub_value(node, "vendorSoftwareId")) == NULL ||
        sscanf(p, "%x", (unsigned int *)&ecu->vendor_sw_did) != 1)
    {
        fota_error("can't find vendorSoftwareId of ECU");
    }

    return 0;
}

int fota_load_fota_bus_file(unsigned int filetype, const char *fpath, item_info_t *item_info)
{
    xml_t *xml;
    xml_node_t *data_node, *list_node, *node_list[FOTA_MAX_ECU];
    int node_cnt, i, ret = 0;
    char path[128];
    memset(path, 0, sizeof(path));

    if (filetype == XML_BUS_FILE_INTER)
    {
        strcpy(path, XML_BACK_BUS_FILE);   
    }
    else if (filetype == XML_BUS_FILE_CFG)
    {
        strcpy(path, XML_BACK_CFG_BUS_FILE);
    }
    else
    {
        fota_error("file type error %d", filetype);
        return -1;
    }

    if ((xml = xml_load(fpath)) == NULL)
    {
        fota_error("load fota bus information file \"%s\" fail", fpath);
        if (file_exists(path))
        {
            ret = file_copy(path, fpath);
            fota_info("copy fota backup bus information to current %s", ret ? "failed" : "succeed");
            if ((xml = xml_load(fpath)) == NULL)
            {
                fota_error("load fota bus information file \"%s\" fail", fpath);
                if ((xml = xml_load(path)) == NULL)
                {
                    fota_error("load fota backup bus information file \"%s\" fail", fpath);
                    return -1;
                }
            }
        }
        else
        {
            return -1;
        }
    }
    else
    {
        if (DIAG_EMMC_OK != get_emmc_status())
        {
            fota_error("sdcard load failed!");
        }
        else
        {
            ret = file_copy(fpath, path);
            fota_info("fota bus info file backup %s", ret ? "failed" : "succeed");
        }
    }

    if (fpath)
    {
        fota_info("xml cfg bus information is %s", fpath);
    }

    if ((data_node = xml_get_node(xml, "DATA")) == NULL)
    {
        fota_error("can't find DATA node in \"%s\"", fpath);
        xml_free(xml);
        return -1;
    }
    else
    {
        if ((list_node = xml_get_sub_node(data_node, "LIST")) == NULL)
        {
            fota_error("can't find LIST node in \"%s\"", fpath);
            xml_free(xml);
            return -1;
        }
        else
        {
            node_cnt = xml_get_sub_node_lst(list_node, "ITEM", node_list, FOTA_MAX_ECU);
            if (node_cnt <= 0)
            {
                fota_error("can't find ITEM node in \"%s\"", fpath);
                xml_free(xml);
                return -1;
            }

            if (node_cnt > FOTA_MAX_ECU)
            {
                fota_error("too many ITEM: %d(max: %d) in \"%s\"", node_cnt, FOTA_MAX_ECU, fpath);
                xml_free(xml);
                return -1;
            }

            for (i = 0; i < node_cnt; i++)
            {
                if (fota_load_fota_ecu_info(node_list[i], item_info + i) != 0)
                {
                    fota_error("load ITEM %d failed", i + 1);
                    xml_free(xml);
                    return -1;
                }
            }
        }
    }

    xml_free(xml);
    return 0;
}

static int fota_load_ver(xml_node_t *node, fota_ver_t *ver)
{
    char *p;

    if ((p = xml_get_sub_value(node, "version")) == NULL)
    {
        fota_error("can't find version");
        return -1;
    }
    fota_info("version: %s", p);

    if (strlen(p) >= sizeof(ver->ver))
    {
        fota_error("version is too long, max(%d)", sizeof(ver->ver) - 1);
        return -1;
    }

    strcpy(ver->ver, p);

    if ((p = xml_get_sub_value(node, "file/patch")) == NULL)
    {
        fota_error("can't find image file");
        return -1;
    }
    fota_info("file/patch: %s", p);

    if (p[0] != '/')
    {
        fota_error("file path \"%s\" must start with '/'", p);
        return -1;
    }

    if (strlen(p) >= sizeof(ver->fpath))
    {
        fota_error("image file path \"%s\" is too long, max(%d)", sizeof(ver->fpath) - 1);
        return -1;
    }

    strcpy(ver->fpath, p);

    if ((p = xml_get_sub_value(node, "file/format")) == NULL)
    {
        fota_error("can't find image format");
        return -1;
    }
    fota_info("file/format: %s", p);

    if (strcasecmp(p, "S19") == 0)
    {
        // ver->img_load = (void*)fota_load_s19;
        ver->img_load = (void *)ud_Img_LoadS19ToFile;
        ver->img_calc = (void *)fota_calc_s19;
    }
    else if (strcasecmp(p, "S19W2") == 0)
    {
        // ver->img_load = (void*)fota_load_s19;
        ver->img_load = (void *)ud_Img_LoadS19ToFile;
        ver->img_calc = (void *)fota_calc_s19;
        ver->img_attr = 1;
    }
    else if (strcasecmp(p, "HEX") == 0)
    {
        // ver->img_load = (void*)fota_load_hex;
        ver->img_load = (void *)ud_Img_LoadHexToFile;
        ver->img_calc = (void *)fota_calc_hex;
    }
    else if (strcasecmp(p, "BIN") == 0)
    {
        ver->img_load = (void *)fota_load_bin;
        ver->img_calc = (void *)fota_calc_bin;

        if ((p = xml_get_sub_value(node, "file/address")) != NULL)
        {
            sscanf(p, "%X", &ver->img_attr);
        }
    }
    else if (strcasecmp(p, "zip") == 0)
    {
        fota_error("Maybe recv tbox pkg file...");
    }
    else if (strcasecmp(p, "PKG") != 0)
    {
        fota_error("unsupported image format: %s", p);
        return -1;
    }

    return 0;
}

FOTA_PRECONDITION_INFO fota_precondition_info[8];
unsigned char fota_precondition_start_flag = 0;
unsigned char fota_precondition_cnt = 0;
int rollback_flag = 0;
int cgw_upg_time = 0;
int total_upgtime = 0;

static int fota_load_ecu_file(const char *fpath, fota_ecu_t *ecu)
{
    xml_t *xml;
    xml_node_t *ecu_node, *node, *node_lst[MAX(FOTA_MAX_REL_VER, FOTA_MAX_KEY_PAR)];
    char *p;
    int node_cnt, i;
	uint8_t upg_tm[8];
    if ((xml = xml_load(fpath)) == NULL)
    {
        fota_error("load XML file \"%s\" fail", fpath);
        return -1;
    }
    
    if ((ecu_node = xml_get_node(xml, ecu->name)) == NULL)
    {
        fota_error("can't find information of ECU(%s) in \"%s\"", ecu->name, fpath);
        xml_free(xml);
        return -1;
    }

    if ((p = xml_get_sub_value(ecu_node, "upgradetype")) == NULL)
    {
        fota_error("can't find upgrdetype of ECU(%s) in \"%s\"", ecu->name, fpath);
        xml_free(xml);
        return -1;
    }
    sscanf(p, "%02x", (unsigned int*)&ecu->upgtype);
    fota_info("upgradetype: %x", ecu->upgtype);

    if ((p = xml_get_sub_value(ecu_node, "supplierid")) == NULL)
    {
        fota_error("can't find supplierid of ECU(%s) in \"%s\"", ecu->name, fpath);
        xml_free(xml);
        return -1;
    }
    if (strlen(p) >= sizeof(ecu->supplyid))
    {
        fota_error("supplyid is too long, max(%d)", sizeof(ecu->supplyid) - 1);
        return -1;
    }
    strcpy(ecu->supplyid, p);

    if ((p = xml_get_sub_value(ecu_node, "hwversion")) == NULL)
    {
        fota_error("can't find hardware version of ECU(%s) in \"%s\"", ecu->name, fpath);
        xml_free(xml);
        return -1;
    }

    if (strlen(p) >= sizeof(ecu->hw_ver))
    {
        fota_error("version is too long, max(%d)", sizeof(ecu->hw_ver) - 1);
        return -1;
    }
    
    strcpy(ecu->hw_ver, p);

    if ((p = xml_get_sub_value(ecu_node, "ECUnumber")) == NULL)
    {
        fota_error("can't find ECUnumber of ECU(%s) in \"%s\"", ecu->name, fpath);
        xml_free(xml);
        return -1;
    }
    if (strlen(p) >= sizeof(ecu->partno))
    {
        fota_error("partno is too long, max(%d)", sizeof(ecu->partno) - 1);
        return -1;
    }
    strcpy(ecu->partno, p);

    if ((node = xml_get_sub_node(ecu_node, "flashver")) == NULL)
    {
        fota_error("can't find target version of ECU(%s) in \"%s\"", ecu->name, fpath);
        xml_free(xml);
        return -1;
    }
    
    if (fota_load_ver(node, &ecu->tar) != 0)
    {
        fota_error("load target version of ECU(%s) fail", ecu->name);
        xml_free(xml);
        return -1;
    }

    ecu->tar.ecu = ecu;

    if ((node = xml_get_sub_node(ecu_node, "flashdrv")) != NULL)
    {
        if (fota_load_ver(node, &ecu->drv) != 0)
        {
            fota_error("load flash driver of ECU(%s) fail", ecu->name);
            xml_free(xml);
            return -1;
        }
        
        ecu->drv.ecu = ecu;
    }
    
    node_cnt = xml_get_sub_node_lst(ecu_node, "relver", node_lst, FOTA_MAX_REL_VER);

    if (node_cnt > FOTA_MAX_REL_VER)
    {
        fota_error("too many related version(max %d) of ECU(%s) in \"%s\"", 
            FOTA_MAX_REL_VER, ecu->name, fpath);
        xml_free(xml);
        return -1;
    }

    for (i = 0; i < node_cnt; i++)
    {
        if (fota_load_ver(node_lst[i], ecu->rel + i) != 0)
        {
            fota_error("load related version %d of ECU(%s) fail", i + 1, ecu->name);
            xml_free(xml);
            return -1;
        }
        
        ecu->rel[i].ecu = ecu;
    }

    node_cnt = xml_get_sub_node_lst(ecu_node, "keypar", node_lst, FOTA_MAX_KEY_PAR);

    if (node_cnt > FOTA_MAX_KEY_PAR)
    {
        fota_error("too many security parameter(max %d) of ECU(%s) in \"%s\"", 
            FOTA_MAX_KEY_PAR, ecu->name, fpath);
        xml_free(xml);
        return -1;
    }

    for (i = 0; i < node_cnt; i++)
    {
        sscanf(node_lst[i]->value, "%X", (unsigned int*)(ecu->key_par + i));
    }

    ecu->key_lvl = 3;
	if ((p = xml_get_sub_value(ecu_node, "keylvl")) != NULL)
    {
        sscanf(p, "%d", &ecu->key_lvl);
    }

    //TODO
    if ((p = xml_get_sub_value(ecu_node, "functionid")) == NULL ||
        sscanf(p, "%x", (unsigned int*)(&ecu->uds_id.fid)) != 1)
    {
        fota_error("can't find functionid of bus");
    }
    else
    {
        fota_info("find functionid(%#x) of ECU(%s)", ecu->uds_id.fid, ecu->name);
    }
    if ((p = xml_get_sub_value(ecu_node, "physicalid")) == NULL ||
        sscanf(p, "%x", (unsigned int*)(&ecu->uds_id.pid)) != 1)
    {
        fota_error("can't find physicalid of bus");
    }
    else
    {
        fota_info("find physicalid(%#x) of ECU(%s)", ecu->uds_id.pid, ecu->name);
    }
    if ((p = xml_get_sub_value(ecu_node, "responseid")) == NULL ||
        sscanf(p, "%x", (unsigned int*)(&ecu->uds_id.rid)) != 1)
    {
        fota_error("can't find responseid of bus");
    }
    else
    {
        fota_info("find responseid(%#x) of ECU(%s)", ecu->uds_id.rid, ecu->name);
    }

    fota_info("ecn name:%s", ecu->name);
    if(strcmp(ecu->name,"CGW") == 0)
    {
	    if ((p = xml_get_sub_value(ecu_node, "upgradetime")) == NULL)
	    {
	        fota_error("can't find upgradetime of ECU(%s) in \"%s\"", ecu->name, fpath);
	        xml_free(xml);
	        return -1;
	    }
	    strcpy((char *)upg_tm, p);
        fota_info("cgw upgtime str:%s", upg_tm);
        cgw_upg_time = atoi((const char *)upg_tm);
        fota_info("cgw upgtime value:%d", cgw_upg_time);
    }
	xml_free(xml);
    return 0;
}

// int fota_load_bus(bus_inf_t *bus)
// {
//     int ret = fota_load_bus_file(XML_BUS_FILE_CFG,XML_CFG_BUS_FILE,bus);
//     if(ret == 0)
//     {
//         fota_info("load bus cfg");
//         return(ret);
//     }

//     return fota_load_bus_file(XML_BUS_FILE_INTER,XML_BUS_FILE, bus);
// }

int fota_load_fota_bus(item_info_t *item_info)
{
    int ret = fota_load_fota_bus_file(XML_BUS_FILE_CFG, XML_CFG_BUS_FILE, item_info);
    if (ret == 0)
    {
        fota_info("load fota cfg bus");
        return (ret);
    }

    return fota_load_fota_bus_file(XML_BUS_FILE_INTER, XML_BUS_FILE, item_info);

}

int fota_load(char *root, fota_t *fota)
{
    xml_t *xml;
    xml_node_t *node, *ecu_lst[FOTA_MAX_ECU];
    char fpath[256], *p = root + strlen(root);
    int ecu_cnt, i;
	//unsigned char auCanId[4];
	//unsigned char auDataValue[1];

    while (*(p - 1) == '/')
    {
        *(--p) = 0;
    }

    memset(fota, 0, sizeof(fota_t));

    if (fota_load_fota_bus(fota->item) != 0)
    {
        fota_error("load bus information fail");
        return -1;
    }
    else
    {
        fota_info("load bus information succeed");
    }

    if (strlen(root) >= sizeof(fota->root))
    {
        fota_error("root path \"%s\" is too long", root);
        return -1;
    }
    strcpy(fota->root, root);
    
    if (strlen(root) + strlen(XML_FOTA_FILE) >= sizeof(fpath))
    {
        fota_error("file path \"%s\" + \"%s\" is too long(max %d)",
            root, XML_FOTA_FILE, sizeof(fpath) - 1);
        return -1;
    }
    strcpy(fpath, root);
    strcat(fpath, XML_FOTA_FILE);
    
    if ((xml = xml_load(fpath)) == NULL)
    {
        fota_error("load FOTA information file \"%s\" fail", fpath);
        return -1;
    }
    else
    {
        fota_info("load FOTA information file \"%s\" succeed", fpath);
    }

    if ((node = xml_get_node(xml, "fota")) == NULL)
    {
        fota_error("can't find FOTA information in \"%s\"", fpath);
        xml_free(xml);
        return -1;
    }

    if ((p = xml_get_sub_value(node, "name")) != NULL)
    {
        strncpy(fota->name, p, sizeof(fota->name) - 1);
    }

    if ((p = xml_get_sub_value(node, "vehicle")) != NULL)
    {
        strncpy(fota->vehi, p, sizeof(fota->vehi) - 1);
    }

    if ((p = xml_get_sub_value(node, "description")) != NULL)
    {
        strncpy(fota->desc, p, sizeof(fota->desc) - 1);
    }

    if ((p = xml_get_sub_value(node, "version")) != NULL)
    {
        strncpy(fota->ver, p, sizeof(fota->ver) - 1);
    }

	if ((p = xml_get_sub_value(node, "IFsourcever")) != NULL)
    {
    	fota_info("roll back flag:%c",p[0]);
        if(p[0] == '1')
        {
			rollback_flag = 1;
			fota_info("ECU is not support rollback! flag%d",rollback_flag);
		}
        else
        {
            rollback_flag = 0;
        }
    }
   /*
	if ((node = xml_get_sub_node(node, "ecurel")) == NULL)
	{
        fota_info("can't find FOTA ecurel in \"%s\"", fpath);
		xml_free(xml);
		return -1;
	}
     ecu_cnt = xml_get_sub_node_lst(node, "ecuname", ecu_lst, FOTA_MAX_ECU);

    if (ecu_cnt == 0)
    {
        fota_info("can't find ECU name in \"%s\"", fpath);
        xml_free(xml);
        return -1;
    }

    if (ecu_cnt > FOTA_MAX_ECU)
    {
        fota_info("too many ECU name(max %d) in \"%s\"", FOTA_MAX_ECU, fpath);
        xml_free(xml);
        return -1;
    }
    for (i = 0; i < ecu_cnt; i++)
    {
       ;
	
    }
	
  */
#if 0
    if ((p = xml_get_sub_value(node, "functionid")) == NULL ||
        sscanf(p, "%X", &fota->fid) != 1)
    {
        fota_info("can't find function ID");
        xml_free(xml);
        return -1;
    }
#endif
    if ((node = xml_get_sub_node(node, "strategy")) == NULL)
    {
        fota_error("can't find FOTA strategy in \"%s\"", fpath);
        xml_free(xml);
        return -1;
    }

    {
        char *ptm = NULL;
        if ((ptm = xml_get_sub_value(node, "upgradetime")) == NULL)
        {
            fota_error("can't find FOTA upgradetime in strategy in \"%s\"", fpath);
            xml_free(xml);
            return -1;
        }
        fota_info("total upgtime str:%s", ptm);
        total_upgtime = atoi((const char *)ptm);
        fota_info("total upgtime value:%d", total_upgtime);
    }

    fota_precondition_cnt = 0;
	fota_precondition_start_flag = 0;
	#if 1
    for(i=0;i<8;i++)
    {
      memset((void *)&fota_precondition_info[i],0,sizeof(FOTA_PRECONDITION_INFO));
	}
   #endif
	
	ecu_cnt = xml_get_sub_node_lst(node, "condition", ecu_lst, FOTA_MAX_CON_PAR);
    if (ecu_cnt > FOTA_MAX_CON_PAR)
    {
        fota_error("too many security parameter:%d(max %d) in \"%s\"", ecu_cnt,
            FOTA_MAX_CON_PAR,fpath);
        xml_free(xml);
        return -1;
    }
    else
    {
        fota_info("fota get condition num:%d in \"%s\"", ecu_cnt, fpath);
    }
    fota_precondition_cnt = ecu_cnt;
	fota_info("aa");
    {
        extern volatile unsigned char g_ota_precondition[10];
        for (i = 1; i < sizeof(g_ota_precondition); i++)
        {
            fota_info("g_ota_precondition[%d]=%d", i, g_ota_precondition[i]);
            g_ota_precondition[i] = 0;
        }
    }
    for (i = 0; i < ecu_cnt; i++)
    {
        fota_precondition_info[i].u8Number = (ecu_lst[i]->value[0]-0x30)*10 + (ecu_lst[i]->value[1]-0x30);
        fota_info("fota get condition[%d]:%d", i, fota_precondition_info[i].u8Number);
        fota_precondition_start_flag = 1;
    }
	fota_info("bb");
    ecu_cnt = xml_get_sub_node_lst(node, "ecu", ecu_lst, FOTA_MAX_ECU);
    fota_info("get ecu_cnt:%d from(%s)", ecu_cnt, fpath);

    if (ecu_cnt == 0)
    {
        fota_error("can't find ECU description in \"%s\"", fpath);
        xml_free(xml);
        return -1;
    }

    if (ecu_cnt > FOTA_MAX_ECU)
    {
        fota_error("too many ECU descriptions(max %d) in \"%s\"", FOTA_MAX_ECU, fpath);
        xml_free(xml);
        return -1;
    }
	fota_info("cc");

    for (i = 0; i < ecu_cnt; i++)
    {
        xml_node_t *node = ecu_lst[i];
        fota_ecu_t *ecu = fota->ecu + i;
        
        if ((p = xml_get_sub_value(node, "name")) == NULL)
        {
            fota_error("can't find name of ECU %d", i + 1);
            xml_free(xml);
            return -1;
        }

        if (strlen(p) >= sizeof(ecu->name))
        {
            fota_error("name \"%s\" is too long for ECU %d", p, i + 1);
            xml_free(xml);
            return -1;
        }

        strcpy(ecu->name, p);

        if ((p = xml_get_sub_value(node, "infoname")) == NULL)
        {
            fota_error("can't find information file of ECU(%s)", ecu->name);
            xml_free(xml);
            return -1;
        }

        if (p[0] != '/')
        {
            fota_error("file path \"%s\" must start with '/'", p);
            xml_free(xml);
            return -1;
        }

        if (strlen(root) + strlen(p) >= sizeof(fpath))
        {
            fota_error("file path \"%s\" + \"%s\" is too long(max %d)",
                root, p, sizeof(fpath) - 1);
            xml_free(xml);
            return -1;
        }
        strcpy(fpath, root);
        strcat(fpath, p);
		 if(rollback_flag == 0)
		 {
	        if ((node = xml_get_sub_node(node, "sourcever")) == NULL)
	        {
	            fota_error("can't find source version of ECU(%s)", ecu->name);            
	            xml_free(xml);
	            return -1;
	        }
	        if (fota_load_ver(node, &ecu->src) != 0)
	        {
	            fota_error("load source version of ECU(%s) fail", ecu->name);
	            xml_free(xml);
	            return -1;
	        }
		 }
	 	 else
		 {
			 fota_info("ECU is not support rollback! flag %d",rollback_flag);
		 }
		 fota_info("ee");

        ecu->src.ecu = ecu;
        
        if (fota_load_ecu_file(fpath, ecu) != 0)
        {
            fota_error("load information file for ECU(%s) fail", ecu->name);
            xml_free(xml);
            return -1;
        }
        else
        {
            fota_info("load information file for ECU(%s) file(%s) succeed", ecu->name, fpath);
        }

        ecu->fota = fota;
    }
    
    fota_upgst_set_ecu_num(0, ecu_cnt);
    fota->ecu_cnt  = ecu_cnt;
    fota->security = foton_security;
    fota->check[0] = foton_check0;
    fota->check[1] = foton_check1;
    fota->check[2] = foton_check2;
    fota->erase    = foton_erase;
    fota->swver    = foton_swver;
    fota->hwver    = foton_hwver;
    fota->verstr   = foton_verstr;
    xml_free(xml);
    return 0;
}


