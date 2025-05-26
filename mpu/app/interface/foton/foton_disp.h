#ifndef __FOTON_INFO_H__
#define __FOTON_INFO_H__


typedef struct
{
    const char *name;
    int trans;
    const char *(*strfunc)(int);
} ft_disp_t;

static inline const char *str_vehi_type(const int type)
{
    switch (type)
    {
        case FT_VEHITYPE_ELECT:
            return "电动";

        case FT_VEHITYPE_HYBIRD:
            return "混动";

        case FT_VEHITYPE_GASFUEL:
            return "燃油";

        default:
            return "未知";
    }
}

static inline const char *str_vehi_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "启动";

        case 0x02:
            return "熄火";

        case 0x03:
            return "其他";

        case 0xfe:
            return "异常";

        case 0xff:
            return "无效";

        default:
            return "未知";
    }
}

static inline const char *str_charge_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "停车充电";

        case 0x02:
            return "行驶充电";

        case 0x03:
            return "未充电";

        case 0x04:
            return "充电完成";

        case 0xfe:
            return "异常";

        case 0xff:
            return "无效";

        default:
            return "未知";
    }
}

static inline const char *str_vehi_mode(const int mode)
{
    switch (mode)
    {
        case 0x01:
            return "纯电";

        case 0x02:
            return "混动";

        case 0x03:
            return "燃油";

        case 0xfe:
            return "异常";

        case 0xff:
            return "无效";

        default:
            return "未知";
    }
}

static inline const char *str_dcdc_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "工作";

        case 0x02:
            return "断开";

        case 0xfe:
            return "异常";

        case 0xff:
            return "无效";

        default:
            return "未知";
    }
}

static inline const char *str_shift_state(const int state)
{
    static char str[8];

    switch (state)
    {
        case 'R':
        case 'P':
        case 'N':
        case 'D':
        case '1' ... '6':
            sprintf(str, "%c-挡", state);
            return str;

        default:
            return "未知";
    }
}

static inline const char *str_motor_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "耗电";

        case 0x02:
            return "发电";

        case 0x03:
            return "关闭";

        case 0x04:
            return "准备";

        case 0xfe:
            return "异常";

        case 0xff:
            return "无效";

        default:
            return "未知";
    }
}

static inline const char *str_engin_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "启动";

        case 0x02:
            return "关闭";

        case 0xfe:
            return "异常";

        case 0xff:
            return "无效";

        default:
            return "未知";
    }
}

static inline void ft_disp_vinf(const ft_vehi_t *vehi)
{
    static const ft_disp_t disp_vinf[] =
    {
        {"车辆状态", member_offset(ft_vehi_t, state_tbl), str_vehi_state},
        {"充电状态", member_offset(ft_vehi_t, charge_tbl), str_charge_state},
        {"车    速", -1, 0},
        {"累计里程", -1, 0},
        {"总 电 压", -1, 0},
        {"总 电 流", -1, 0},
        {"电池 SOC", -1, 0},
        {"DCDC状态", member_offset(ft_vehi_t, dcdc_tbl), str_dcdc_state},
        {"档位状态", member_offset(ft_vehi_t, shift_tbl), str_shift_state},
        {"绝缘电阻", -1, 0},
        {"加速踏板", -1, 0},
        {"制动踏板", -1, 0},
        {"驱动状态", -1, 0},
        {"制动状态", -1, 0},
        {"运行模式", member_offset(ft_vehi_t, mode_tbl), str_vehi_mode},
        {"电池剩余能量", -1, 0},
        {"制冷状态", -1, 0},
        {"制热状态", -1, 0},
        {"电池加热状态", -1, 0},
        {"ready信号", -1, 0},
        {"单体电芯平均温度", -1, 0},
        {"DCDC温度", -1, 0},
        {"DCDC电流", -1, 0},
        {"DCDC电压", -1, 0},
        {"1号快充枪插座温度", -1, 0},
        {"2号快充枪插座温度", -1, 0},
        {"远光灯状态", -1, 0},
        {"近光灯状态", -1, 0},
        {"安全带状态", -1, 0},
        {"雨刮状态", -1, 0},        
        {"左侧玻璃升降器状态", -1, 0},
        {"右侧玻璃升降器状态", -1, 0},
        {"驾驶侧车门状态", -1, 0},
        {"乘客侧车门状态", -1, 0},
        {"喇叭状态", -1, 0},
        {"动力电池充电需求", -1, 0},
        {"动力电池加热需求", -1, 0},
        {"充电方式", -1, 0},
        {"仪表盘速度", -1, 0},
        {"VCU故障等级", -1, 0},
        {"加速踏板状态", -1, 0}
    };

    int i;

    shellprintf(" |-[车辆类型]:     %s(这不是运行模式)\r\n", str_vehi_type(vehi->vehi_type));

    for (i = 0; i < FT_VINF_ACCPEDALST; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", disp_vinf[i].name);

        if ((sig = dbc_get_signal_from_id(vehi->info[i])) != NULL)
        {
            shellprintf("     %-40s 总线值: %-16.6lf %-8s", sig->name, sig->curr_val, sig->unit);

            if (disp_vinf[i].trans >= 0)
            {
                uint8_t *trans_tbl = (uint8_t *)vehi + disp_vinf[i].trans;
                uint8_t trans_val = trans_tbl[(uint8_t)(sig->curr_val)];

                shellprintf(" 转换值: %s(0x%02X)", disp_vinf[i].strfunc(trans_val), trans_val);
            }
        }
        else
        {
            shellprintf("     ***未定义***");
        }

        shellprintf("\r\n");
    }

    shellprintf(" |-[转 换 表]\r\n");

    shellprintf(" |  |-[车辆状态]:  总线值      转换值\r\n");

    for (i = 0; i < sizeof(vehi->state_tbl); i++)
    {
        if (vehi->state_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_vehi_state(vehi->state_tbl[i]), vehi->state_tbl[i]);
        }
    }

    shellprintf(" |  |-[充电状态]:  总线值      转换值\r\n");

    for (i = 0; i < sizeof(vehi->charge_tbl); i++)
    {
        if (vehi->charge_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_charge_state(vehi->charge_tbl[i]), vehi->charge_tbl[i]);
        }
    }

    shellprintf(" |  |-[DCDC状态]:  总线值      转换值\r\n");

    for (i = 0; i < sizeof(vehi->dcdc_tbl); i++)
    {
        if (vehi->dcdc_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_dcdc_state(vehi->dcdc_tbl[i]), vehi->dcdc_tbl[i]);
        }
    }

    shellprintf(" |  |-[运行模式]:  总线值      转换值\r\n");

    for (i = 0; i < sizeof(vehi->mode_tbl); i++)
    {
        if (vehi->mode_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_vehi_mode(vehi->mode_tbl[i]), vehi->mode_tbl[i]);
        }
    }

    shellprintf(" |  |-[挡    位]:  总线值      转换值\r\n");

    for (i = 0; i < sizeof(vehi->shift_tbl); i++)
    {
        if (vehi->shift_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s\r\n",
                        i, str_shift_state(vehi->shift_tbl[i]));
        }
    }

}


static inline void ft_disp_minf(const ft_motor_t *motor)
{
    static const ft_disp_t disp_minf[] =
    {
        {"电机状态", member_offset(ft_motor_t, state_tbl), str_motor_state},
        {"MCU 温度", -1, 0},
        {"电机转速", -1, 0},
        {"电机转矩", -1, 0},
        {"电机温度", -1, 0},
        {"电机电压", -1, 0},
        {"电机电流", -1, 0},
        {"电机功率", -1, 0},
        {"电机序号", -1, 0},
        {"电机个数", -1, 0},
    };

    int i;

    for (i = 0; i < FT_MINF_MAX; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", disp_minf[i].name);

        if ((sig = dbc_get_signal_from_id(motor->info[i])) != NULL)
        {
            shellprintf("     %-40s 总线值: %-16.6lf %-8s", sig->name, sig->curr_val, sig->unit);

            if (disp_minf[i].trans >= 0)
            {
                uint8_t *trans_tbl = (uint8_t *)motor + disp_minf[i].trans;
                uint8_t trans_val = trans_tbl[(uint8_t)(sig->curr_val)];

                shellprintf(" 转换值: %s(0x%02X)", disp_minf[i].strfunc(trans_val), trans_val);
            }
        }
        else
        {
            shellprintf("     ***未定义***");
        }

        shellprintf("\r\n");
    }

    shellprintf(" |-[转 换 表]\r\n");

    shellprintf(" |  |-[电机状态]:  总线值      转换值\r\n");

    for (i = 0; i < sizeof(motor->state_tbl); i++)
    {
        if (motor->state_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_motor_state(motor->state_tbl[i]), motor->state_tbl[i]);
        }
    }
}

static inline void ft_disp_finf(const ft_fuelcell_t *fuel)
{
    static const ft_disp_t disp_finf[] =
    {
        {"燃料电池电压"           , -1, 0},
        {"燃料电池电流"           , -1, 0},
        {"燃料消耗率"             , -1, 0},            
        {"氢系统最高温度"         , -1, 0},
        {"氢系统最高温度探针代号" , -1, 0},
        {"氢气最高浓度"           , -1, 0},
        {"氢气最高浓度传感器代号" , -1, 0},
        {"氢气最高压力"           , -1, 0},
        {"氢气最高压力传感器代号" , -1, 0},            
        {"高压DC/DC状态", member_offset(ft_fuelcell_t, hvdcdc), str_dcdc_state},
    };
    
    int i;
    const dbc_sig_t *sig;

    for (i = 0; i < FT_FCINF_MAX; i++)
    {
        if(i >= sizeof(disp_finf)/sizeof(disp_finf[0]))
        {
            break;
        }
        shellprintf(" |-[%-22s]:", disp_finf[i].name);

        if ((sig = dbc_get_signal_from_id(fuel->info[i])) != NULL)
        {
            shellprintf("     %-40s 总线值: %-16.6lf %-8s", sig->name, sig->curr_val, sig->unit);

            if (disp_finf[i].trans >= 0)
            {
                uint8_t *trans_tbl = (uint8_t *)fuel + disp_finf[i].trans;
                uint8_t trans_val = trans_tbl[(uint8_t)(sig->curr_val)];

                shellprintf(" 转换值: %s(0x%02X)", disp_finf[i].strfunc(trans_val), trans_val);
            }
        }
        else
        {
            shellprintf("     ***未定义***");
        }

        shellprintf("\r\n");
    }

    shellprintf(" |-[温度探针列表]\r\n");
    for (i = 0; i < fuel->temp_cnt; i++)
    {
        const dbc_sig_t *temp;
        temp = dbc_get_signal_from_id(fuel->temp[i]);
        shellprintf(" |-[探针-%d]     %-30s 总线值: %-16.6lf %-8s\r\n", i, temp->name, temp->curr_val, temp->unit);
    }
    
    shellprintf(" |-[转 换 表]\r\n");
    shellprintf(" |  |-[高压DCDC状态]:  总线值      转换值\r\n");

    for (i = 0; i < sizeof(fuel->hvdcdc); i++)
    {
        if (fuel->hvdcdc[i] != 0)
        {
            shellprintf(" |  |                  0x%02X        %s(0x%02X)\r\n",
                        i, str_dcdc_state(fuel->hvdcdc[i]), fuel->hvdcdc[i]);
        }
    }
}

static inline void ft_disp_binf(const ft_batt_t *batt)
{
    int i;
    const dbc_sig_t *sig;

    shellprintf(" |-[电池电压]:");

    if ((sig = dbc_get_signal_from_id(batt->voltage)) != NULL)
    {
        shellprintf("     %-40s 总线值: %-16.6lf %-8s\r\n", sig->name, sig->curr_val, sig->unit);
    }
    else
    {
        shellprintf("     ***未定义***\r\n");
    }

    shellprintf(" |-[电池电流]:");

    if ((sig = dbc_get_signal_from_id(batt->current)) != NULL)
    {
        shellprintf("     %-40s 总线值: %-16.6lf %-8s\r\n", sig->name, sig->curr_val, sig->unit);
    }
    else
    {
        shellprintf("     ***未定义***\r\n");
    }

    shellprintf(" |-[单体信息]  (总共%d个)\r\n", batt->cell_cnt);

    for (i = 0; i < batt->cell_cnt; i++)
    {
        shellprintf(" |  |-[单体-%03d]:", i + 1);

        if ((sig = dbc_get_signal_from_id(batt->cell[i])) != NULL)
        {
            shellprintf("  %-40s 总线值: %-16.6lf %-8s\r\n", sig->name, sig->curr_val, sig->unit);
        }
        else
        {
            shellprintf("  ***未定义***\r\n");
        }
    }

    shellprintf(" |-[温度信息]  (总共%d个)\r\n", batt->temp_cnt);

    for (i = 0; i < batt->temp_cnt; i++)
    {
        shellprintf(" |  |-[温度-%03d]:", i + 1);

        if ((sig = dbc_get_signal_from_id(batt->temp[i])) != NULL)
        {
            shellprintf("  %-40s 总线值: %-16.6lf %-8s\r\n", sig->name, sig->curr_val, sig->unit);
        }
        else
        {
            shellprintf("  ***未定义***\r\n");
        }
    }
}

static inline void ft_disp_xinf(const int *extr)
{
    int i;

    static const char *xstr[] =
    {
        "最高单体包号",
        "最高单体序号",
        "最高单体电压",
        "最低单体包号",
        "最低单体序号",
        "最低单体电压",
        "最高温度包号",
        "最高温度序号",
        "最高电池温度",
        "最低温度包号",
        "最低温度序号",
        "最低电池温度",
    };

    for (i = 0; i < FT_XINF_MAX; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", xstr[i]);

        if ((sig = dbc_get_signal_from_id(extr[i])) != NULL)
        {
            shellprintf(" %-40s 总线值: %-16.6lf %-8s\r\n", sig->name, sig->curr_val, sig->unit);
        }
        else
        {
            shellprintf(" ***未定义***\r\n");
        }
    }
}

static inline void ft_disp_einf(const ft_engin_t *engin)
{
    static const ft_disp_t disp_einf[] =
    {
        {"引擎状态", member_offset(ft_engin_t, state_tbl), str_engin_state},
        {"曲轴转速", -1, 0},
        {"燃油消耗", -1, 0},
    };

    int i;

    for (i = 0; i < FT_EINF_MAX; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", disp_einf[i].name);

        if ((sig = dbc_get_signal_from_id(engin->info[i])) != NULL)
        {
            shellprintf("     %-40s 总线值: %-16.6lf %-8s", sig->name, sig->curr_val, sig->unit);

            if (disp_einf[i].trans >= 0)
            {
                uint8_t *trans_tbl = (uint8_t *)engin + disp_einf[i].trans;
                uint8_t trans_val = trans_tbl[(uint8_t)(sig->curr_val)];

                shellprintf(" 转换值: %s(0x%02X)", disp_einf[i].strfunc(trans_val), trans_val);
            }
        }
        else
        {
            shellprintf("     ***未定义***");
        }

        shellprintf("\r\n");
    }

    shellprintf(" |-[转 换 表]\r\n");

    shellprintf(" |  |-[引擎状态]:  总线值      转换值\r\n");

    for (i = 0; i < sizeof(engin->state_tbl); i++)
    {
        if (engin->state_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_engin_state(engin->state_tbl[i]), engin->state_tbl[i]);
        }
    }
}

static inline void ft_disp_winf(const int *warn)
{
    int i;

    static const char *wstr[] =
    {
        "温度差异报警",
        "电池高温报警",
        "电池过压报警",
        "电池欠压报警",
        "SOC 过低报警",
        "单体过压报警",
        "单体欠压报警",
        "SOC 过高报警",
        "SOC 跳变报警",
        "电池匹配报警",
        "单体差异报警",
        "绝缘异常报警",
        "DCDC温度报警",
        "制动系统报警",
        "DCDC状态报警",
        "MCU 温度报警",
        "高压互锁报警",
        "电机温度报警",
        "电池过充报警",
        "单体电压不均衡一级(静态)",
        "放电电流超限二级",
        "放电电流超限三级",
        "电池低温报警",
        "温度不均衡一级",
        "BMS低压供电电压异常报警(过低故障)",
        "BMS低压供电电压异常报警(过高故障)",
		"加热回路故障一级",
		"MSD断路故障",
		"总负继电器断路故障",
		"直流充电插座温度过高",
		"预充继电器/预充电阻断路",
		"子板单体电压采集故障二级",
		"子板温度采集故障一级",
		"加热回路故障二级",
		"单体电压过高二级",
		"总电压过高二级",
		"温度过高一级",
		"绝缘故障一级",
		"总正/预充接触器粘连",
		"总负继电器粘连",
		"电流传感器故障",
		"接收VCU报文接收超时",
		"从控板通讯故障",
		"子板温度采集故障二级",
		"充电插座NTC故障",
		"CC2故障",
		"快充CAN通讯故障",
		"加热膜接触器故障断路报警",
		"OBC报文接收超时",
		"总电压过低三级",
		"加热接触器粘连3级故障",
	    "充电电流超限报警3级",
        "单体严重过放保护",
        "单体电压过低三级",
        "电池包火灾报警",
        "低压蓄电池电压高",
		"MCU RollingCounter异常	",
		"BMS RollingCounter异常	",
		"DCDC RollingCounter异常",
		"DCDC报文接收超时",
		"制动MCU RollingCounter异常	",
		"转向MCU RollingCounter异常",
		"转向MCU报文接收超时",
		"ABS RollingCounter异常	",
		"ABS报文接收超时",
		"ABS节点丢失",
		"HTCU RollingCounter异常",
		"HTCU报文接收超时",
		"FCU RollingCounter异常	",
		"FCU报文接收超时",
		"TCU RollingCounter异常	",
		"TCU报文接收超时",
		"BMS唤醒信号驱动通道开路",
		"BCU/BMS唤醒信号驱动通道对电源短路",
		"BCU/BMS唤醒信号驱动通道对地短路",
		"高速风扇继电器驱动通道对地短路",
		"高速风扇继电器驱动通道对电源短路",
		"高速风扇继电器驱动通道开路",
		"冷却水泵继电器驱动通道对地短路",
		"冷却水泵继电器驱动通道对电源短路",
		"冷却水泵继电器驱动通道对电源开路",
	    "低速风扇继电器驱动通道开路",
        "低速风扇继电器驱动通道对电源短路",
        "低速风扇继电器驱动通道对地短路",
        "空调制冷批准控制线对电源短路故障",
        "空调制冷批准控制线对地短路故障",
		"空调制冷批准控制线开路故障",
		"PTC控制继电器驱动通道开路",
		"PTC控制继电器驱动通道对电源短路",
		"PTC控制继电器驱动通道对地短路",
		"油门踏板传感器信号1采样线对地短路",
		"油门踏板传感器信号1采样线对电源短路",
		"油门踏板传感器信号2采样线对地短路",
		"油门踏板传感器信号2采样线对电源短路",
		"空调温度传感器对电源短路",
		"空调温度传感器对地短路",
		"大气压力传感器对电源短路",
		"大气压力传感器对地短路",
		"VCU BCAN BUSOFF故障",
		"高边驱动芯片(U702)过热",
		"高边驱动芯片(U702)故障	",
		"传感器供电电源电压欠压故障",
		"传感器供电电源电压过压故障",
		"低压蓄电池电压低",
		"挡位故障",
		"MCU报文接收超时",
		"BMS报文接收超时",
		"DCDC节点丢失",
		"制动MCU报文接收超时",
		"制动MCU节点丢失",
		"转向MCU节点丢失",
		"HTCU节点丢失",
        "FCU节点丢失",
        "TCU节点丢失",
        "DCDC激活控制线对电源短路或开路故障",
        "DCDC激活控制线对地短路或过温故障",
		"PEU_RUN电供电唤醒继电器(驱动电机控制器使能信号)驱动通道开路",
		"PEU_RUN电供电唤醒继电器(驱动电机控制器使能信号)驱动通道对电源短路",
		"PEU_RUN电供电唤醒继电器(驱动电机控制器使能信号)驱动通道对地短路",
		"真空泵继电器驱动通道开路",
		"真空泵继电器驱动通道对电源短路",
		"真空泵继电器驱动通道对地短路",
		"真空度传感器信号对电源短路",
		"真空度传感器信号对地短路",
		"真空泵漏气故障",
		"真空泵超时故障",
		"真空泵失效故障",
		"气泵漏气故障",
		"气泵泵超时故障",
		"气泵泵失效故障",
		"MVCU供电电源芯片过热",
		"两路油门位置信号同步校验故障",
		"BMS节点丢失",
		"主芯片供电电源欠压故障",
		"主芯片供电电源过压故障",
		"MVCU供电电源芯片watchdog故障",
		"MCU节点丢失",
		"输入过压故障",
		"输入欠压故障",
		"输出过压故障",
		"输出欠压故障",
        "输入过流故障",
        "输出过流故障",
        "二级过温故障",
        "输出短路故障",
		"DC/DC硬件故障",
		"通讯超时",
		"内部通讯故障",
		"MCU母线过压故障_1级",
		"MCU母线欠压故障_1级",
		"反向超速故障",
		"MCU主动放电失败故障",
		"三相电流不平衡故障",
		"IGBT驱动电路过流故障(U相)_2级",
		"IGBT驱动电路过流故障(V相)_2级",
		"IGBT驱动电路过流故障(W相)_2级",
		"MCU母线过压故障_2级",
		"MCU母线欠压故障_2级",
		"IGBT过温故障_2级",
		"驱动电机过温故障_2级",
		"正向超速故障_2级",
		"MCU_BUSOFF故障_2级",
		"MCU程序超时故障",
		"VCU节点丢失",
		"MCU_EEPROM故障",
		"堵转故障",
		"变频器过载报警",
		"电机过载故障",
		"正向超速故障_1级",
		"U相电流传感器零位故障",
		"V相电流传感器零位故障",
        "W相电流传感器零位故障",
        "IGBT驱动电路过流故障(U相)_3级",
        "IGBT驱动电路过流故障(V相)_3级",
        "IGBT驱动电路过流故障(W相)_3级",
		"母线电流传感器零位故障",
		"MCU母线过流故障",
		"MCU馈电高压断开故障",
		"MCU母线过压故障",
		"MCU母线过压故障_3级",
		"IGBT过温故障_3级",
		"扭矩失控故障",
		"驱动电机过温故障_3级",
		"正向超速故障_3级",
		"IGBT硬件检测故障",
		"IGBT硬件低压检测故障",
		"MCU输出5V电压故障",
		"MCU低压供电电源故障",
		"MCU_BUSOFF故障_3级",
		"MCU母线欠压故障_3级",
		"MCU芯片软件假中断故障",
		"MCU上电自检故障",
		"电机自学习故障",
		"数据溢出故障",
		"相电流硬件检测过流故障",
		"IGBT温度传感器短路或断路故障",
		"电机温度传感器短路或断路故障",
		"MCU旋变解析故障",
		"MCU车速",      
    };

    for (i = 0; i < 19; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", wstr[i]);

        if ((sig = dbc_get_signal_from_id(warn[i])) != NULL)
        {
            shellprintf(" %-40s 总线值: %-16.6lf %-8s\r\n", sig->name, sig->curr_val, sig->unit);
        }
        else
        {
            shellprintf(" ***未定义***\r\n");
        }
    }
}

static inline void ft_disp_custom_winf(int warn[][FT_CUSTOM_MAX_WARN_INFO])
{
    int i, j, subsys;
    static const char *wsubsys[4] = 
    {
        "可充电储能装置",
        "驱动电机",
        "发动机",
        "其他故障"
    };

    static const char *wlevel[3] = 
    {
        "等级1故障",
        "等级2故障",
        "等级3故障"
    };
    
    static const char *wstr[][FT_CUSTOM_MAX_WARN_INFO] =
    {
        {
        "单体电压过高二级",
        "单体电压过低三级",
        "单体电压不均衡一级（静态）",
        "总电压过高二级",
        "总电压过低三级",
        "充电温度过高一级",
        "温度不均衡一级",
        "绝缘故障一级",
        "VCU报文接收超时",
        "OBC报文接收超时",
        "从控板通讯故障",
        "快充CAN通讯故障",
        "加热回路故障一级",
        "加热回路故障二级",
        "加热接触器粘连三级故障",
        "CC2故障",
        "直流充电插座温度过高",
        "总正/预充接触器粘连",
        "总负继电器粘连",
        "电流传感器故障",
        "MSD断路故障",
        "总负继电器断路故障",
        "预充继电器断路",
        "子板单体电压采集故障二级",
        "子板温度采集故障一级",
        "子板温度采集故障二级"
        },
        {
        "相电流硬件检测过流故障",
        "三相电流不平衡故障",
        "U相电流传感器零位故障",
        "V相电流传感器零位故障",
        "W相电流传感器零位故障",
        "IGBT驱动电路过流故障(U相)_3级",
        "IGBT驱动电路过流故障(V相)_3级",
        "IGBT驱动电路过流故障(W相)_3级",
        "IGBT驱动电路过流故障(U相)_2级",
        "IGBT驱动电路过流故障(V相)_2级",
        "IGBT驱动电路过流故障(W相)_2级",
        "母线电流传感器零位故障",
        "MCU母线过流故障",
        "MCU馈电高压断开故障",
        "MCU母线过压故障（电压采样故障）",
        "MCU母线过压故障_3级",
        "MCU母线过压故障",
        "MCU母线欠压故障_3级",
        "MCU母线欠压故障",
        "IGBT温度传感器短路或断路故障",
        "IGBT过温故障_3级",
        "IGBT过温故障_2级",
        "扭矩失控故障",
        "电机温度传感器短路或断路故障",
        "驱动电机过温故障_3级",
        "驱动电机过温故障_2级",
        "MCU旋变解析故障",
        "正向超速故障_3级",
        "正向超速故障_2级",
        "反向超速故障",
        "IGBT硬件检测故障",
        "IGBT硬件低压检测故障",
        "MCU输出5V电压故障",
        "MCU低压供电电源故障",
        "MCU_BUSOFF故障_3级",
        "MCU_BUSOFF故障_2级",
        "MCU程序超时故障",
        "VCU节点丢失",
        "MCU_EEPROM故障",
        "堵转故障",
        "MCU主动放电失败故障",
        "MCU芯片软件假中断故障",
        "MCU上电自检故障",
        "电机自学习故障",
        "数据溢出故障",
        "变频器过载报警",
        "电机过载故障",
        "正向超速故障_1级(标定用）"
        },
        {0},
        {0}
    };

    for (subsys = 0; subsys < 4; subsys++)
    {
        shellprintf(" |[%s]:\r\n", wsubsys[subsys]);
        
        for (i = 0; i < 3; i++)
        {
            shellprintf("  |[%s]:\r\n", wlevel[i]);
            for (j = 0; j < FT_CUSTOM_MAX_WARN_INFO; j++)
            {
                const dbc_sig_t *sig;
                const char * wsigname = wstr[subsys][j];

                if(wsigname)
                {
                    //shellprintf("   s:%d, i:%d, j:%d, id:%d, %s\r\n", subsys, i, j, warn[subsys * 3 + i][j], wsigname);
                    if ((sig = dbc_get_signal_from_id(warn[subsys * 3 + i][j])) != NULL)
                    {
                        shellprintf("   %-40s(idx:%02x) 总线值: %-16.6lf %-8s sigid:%d\r\n", sig->name, j, sig->curr_val, sig->unit, warn[subsys * 3 + i][j]);
                    }
                    else
                    {
                        shellprintf("   ***未定义***\r\n");
                    }
                }
            }
        }
    }
}

#endif
