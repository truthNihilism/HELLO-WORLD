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
            return "�綯";

        case FT_VEHITYPE_HYBIRD:
            return "�춯";

        case FT_VEHITYPE_GASFUEL:
            return "ȼ��";

        default:
            return "δ֪";
    }
}

static inline const char *str_vehi_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "����";

        case 0x02:
            return "Ϩ��";

        case 0x03:
            return "����";

        case 0xfe:
            return "�쳣";

        case 0xff:
            return "��Ч";

        default:
            return "δ֪";
    }
}

static inline const char *str_charge_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "ͣ�����";

        case 0x02:
            return "��ʻ���";

        case 0x03:
            return "δ���";

        case 0x04:
            return "������";

        case 0xfe:
            return "�쳣";

        case 0xff:
            return "��Ч";

        default:
            return "δ֪";
    }
}

static inline const char *str_vehi_mode(const int mode)
{
    switch (mode)
    {
        case 0x01:
            return "����";

        case 0x02:
            return "�춯";

        case 0x03:
            return "ȼ��";

        case 0xfe:
            return "�쳣";

        case 0xff:
            return "��Ч";

        default:
            return "δ֪";
    }
}

static inline const char *str_dcdc_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "����";

        case 0x02:
            return "�Ͽ�";

        case 0xfe:
            return "�쳣";

        case 0xff:
            return "��Ч";

        default:
            return "δ֪";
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
            sprintf(str, "%c-��", state);
            return str;

        default:
            return "δ֪";
    }
}

static inline const char *str_motor_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "�ĵ�";

        case 0x02:
            return "����";

        case 0x03:
            return "�ر�";

        case 0x04:
            return "׼��";

        case 0xfe:
            return "�쳣";

        case 0xff:
            return "��Ч";

        default:
            return "δ֪";
    }
}

static inline const char *str_engin_state(const int state)
{
    switch (state)
    {
        case 0x01:
            return "����";

        case 0x02:
            return "�ر�";

        case 0xfe:
            return "�쳣";

        case 0xff:
            return "��Ч";

        default:
            return "δ֪";
    }
}

static inline void ft_disp_vinf(const ft_vehi_t *vehi)
{
    static const ft_disp_t disp_vinf[] =
    {
        {"����״̬", member_offset(ft_vehi_t, state_tbl), str_vehi_state},
        {"���״̬", member_offset(ft_vehi_t, charge_tbl), str_charge_state},
        {"��    ��", -1, 0},
        {"�ۼ����", -1, 0},
        {"�� �� ѹ", -1, 0},
        {"�� �� ��", -1, 0},
        {"��� SOC", -1, 0},
        {"DCDC״̬", member_offset(ft_vehi_t, dcdc_tbl), str_dcdc_state},
        {"��λ״̬", member_offset(ft_vehi_t, shift_tbl), str_shift_state},
        {"��Ե����", -1, 0},
        {"����̤��", -1, 0},
        {"�ƶ�̤��", -1, 0},
        {"����״̬", -1, 0},
        {"�ƶ�״̬", -1, 0},
        {"����ģʽ", member_offset(ft_vehi_t, mode_tbl), str_vehi_mode},
        {"���ʣ������", -1, 0},
        {"����״̬", -1, 0},
        {"����״̬", -1, 0},
        {"��ؼ���״̬", -1, 0},
        {"ready�ź�", -1, 0},
        {"�����оƽ���¶�", -1, 0},
        {"DCDC�¶�", -1, 0},
        {"DCDC����", -1, 0},
        {"DCDC��ѹ", -1, 0},
        {"1�ſ��ǹ�����¶�", -1, 0},
        {"2�ſ��ǹ�����¶�", -1, 0},
        {"Զ���״̬", -1, 0},
        {"�����״̬", -1, 0},
        {"��ȫ��״̬", -1, 0},
        {"���״̬", -1, 0},        
        {"��ಣ��������״̬", -1, 0},
        {"�Ҳಣ��������״̬", -1, 0},
        {"��ʻ�೵��״̬", -1, 0},
        {"�˿Ͳ೵��״̬", -1, 0},
        {"����״̬", -1, 0},
        {"������س������", -1, 0},
        {"������ؼ�������", -1, 0},
        {"��緽ʽ", -1, 0},
        {"�Ǳ����ٶ�", -1, 0},
        {"VCU���ϵȼ�", -1, 0},
        {"����̤��״̬", -1, 0}
    };

    int i;

    shellprintf(" |-[��������]:     %s(�ⲻ������ģʽ)\r\n", str_vehi_type(vehi->vehi_type));

    for (i = 0; i < FT_VINF_ACCPEDALST; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", disp_vinf[i].name);

        if ((sig = dbc_get_signal_from_id(vehi->info[i])) != NULL)
        {
            shellprintf("     %-40s ����ֵ: %-16.6lf %-8s", sig->name, sig->curr_val, sig->unit);

            if (disp_vinf[i].trans >= 0)
            {
                uint8_t *trans_tbl = (uint8_t *)vehi + disp_vinf[i].trans;
                uint8_t trans_val = trans_tbl[(uint8_t)(sig->curr_val)];

                shellprintf(" ת��ֵ: %s(0x%02X)", disp_vinf[i].strfunc(trans_val), trans_val);
            }
        }
        else
        {
            shellprintf("     ***δ����***");
        }

        shellprintf("\r\n");
    }

    shellprintf(" |-[ת �� ��]\r\n");

    shellprintf(" |  |-[����״̬]:  ����ֵ      ת��ֵ\r\n");

    for (i = 0; i < sizeof(vehi->state_tbl); i++)
    {
        if (vehi->state_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_vehi_state(vehi->state_tbl[i]), vehi->state_tbl[i]);
        }
    }

    shellprintf(" |  |-[���״̬]:  ����ֵ      ת��ֵ\r\n");

    for (i = 0; i < sizeof(vehi->charge_tbl); i++)
    {
        if (vehi->charge_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_charge_state(vehi->charge_tbl[i]), vehi->charge_tbl[i]);
        }
    }

    shellprintf(" |  |-[DCDC״̬]:  ����ֵ      ת��ֵ\r\n");

    for (i = 0; i < sizeof(vehi->dcdc_tbl); i++)
    {
        if (vehi->dcdc_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_dcdc_state(vehi->dcdc_tbl[i]), vehi->dcdc_tbl[i]);
        }
    }

    shellprintf(" |  |-[����ģʽ]:  ����ֵ      ת��ֵ\r\n");

    for (i = 0; i < sizeof(vehi->mode_tbl); i++)
    {
        if (vehi->mode_tbl[i] != 0)
        {
            shellprintf(" |  |              0x%02X        %s(0x%02X)\r\n",
                        i, str_vehi_mode(vehi->mode_tbl[i]), vehi->mode_tbl[i]);
        }
    }

    shellprintf(" |  |-[��    λ]:  ����ֵ      ת��ֵ\r\n");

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
        {"���״̬", member_offset(ft_motor_t, state_tbl), str_motor_state},
        {"MCU �¶�", -1, 0},
        {"���ת��", -1, 0},
        {"���ת��", -1, 0},
        {"����¶�", -1, 0},
        {"�����ѹ", -1, 0},
        {"�������", -1, 0},
        {"�������", -1, 0},
        {"������", -1, 0},
        {"�������", -1, 0},
    };

    int i;

    for (i = 0; i < FT_MINF_MAX; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", disp_minf[i].name);

        if ((sig = dbc_get_signal_from_id(motor->info[i])) != NULL)
        {
            shellprintf("     %-40s ����ֵ: %-16.6lf %-8s", sig->name, sig->curr_val, sig->unit);

            if (disp_minf[i].trans >= 0)
            {
                uint8_t *trans_tbl = (uint8_t *)motor + disp_minf[i].trans;
                uint8_t trans_val = trans_tbl[(uint8_t)(sig->curr_val)];

                shellprintf(" ת��ֵ: %s(0x%02X)", disp_minf[i].strfunc(trans_val), trans_val);
            }
        }
        else
        {
            shellprintf("     ***δ����***");
        }

        shellprintf("\r\n");
    }

    shellprintf(" |-[ת �� ��]\r\n");

    shellprintf(" |  |-[���״̬]:  ����ֵ      ת��ֵ\r\n");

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
        {"ȼ�ϵ�ص�ѹ"           , -1, 0},
        {"ȼ�ϵ�ص���"           , -1, 0},
        {"ȼ��������"             , -1, 0},            
        {"��ϵͳ����¶�"         , -1, 0},
        {"��ϵͳ����¶�̽�����" , -1, 0},
        {"�������Ũ��"           , -1, 0},
        {"�������Ũ�ȴ���������" , -1, 0},
        {"�������ѹ��"           , -1, 0},
        {"�������ѹ������������" , -1, 0},            
        {"��ѹDC/DC״̬", member_offset(ft_fuelcell_t, hvdcdc), str_dcdc_state},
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
            shellprintf("     %-40s ����ֵ: %-16.6lf %-8s", sig->name, sig->curr_val, sig->unit);

            if (disp_finf[i].trans >= 0)
            {
                uint8_t *trans_tbl = (uint8_t *)fuel + disp_finf[i].trans;
                uint8_t trans_val = trans_tbl[(uint8_t)(sig->curr_val)];

                shellprintf(" ת��ֵ: %s(0x%02X)", disp_finf[i].strfunc(trans_val), trans_val);
            }
        }
        else
        {
            shellprintf("     ***δ����***");
        }

        shellprintf("\r\n");
    }

    shellprintf(" |-[�¶�̽���б�]\r\n");
    for (i = 0; i < fuel->temp_cnt; i++)
    {
        const dbc_sig_t *temp;
        temp = dbc_get_signal_from_id(fuel->temp[i]);
        shellprintf(" |-[̽��-%d]     %-30s ����ֵ: %-16.6lf %-8s\r\n", i, temp->name, temp->curr_val, temp->unit);
    }
    
    shellprintf(" |-[ת �� ��]\r\n");
    shellprintf(" |  |-[��ѹDCDC״̬]:  ����ֵ      ת��ֵ\r\n");

    for (i = 0; i < sizeof(fuel->hvdcdc); i++)
    {
        if (fuel->hvdcdc[i] != 0)
        {
            shellprintf(" |  |                  0x%02X        %s(0x%02X)\r\n",
                        i, str_dcdc_state(fuel->hvdcdc[i]), fuel->hvdcdc[i]);
        }
    }
}


static inline void ft_disp_xinf(const int *extr)
{
    int i;

    static const char *xstr[] =
    {
        "��ߵ������",
        "��ߵ������",
        "��ߵ����ѹ",
        "��͵������",
        "��͵������",
        "��͵����ѹ",
        "����¶Ȱ���",
        "����¶����",
        "��ߵ���¶�",
        "����¶Ȱ���",
        "����¶����",
        "��͵���¶�",
    };

    for (i = 0; i < FT_XINF_MAX; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", xstr[i]);

        if ((sig = dbc_get_signal_from_id(extr[i])) != NULL)
        {
            shellprintf(" %-40s ����ֵ: %-16.6lf %-8s\r\n", sig->name, sig->curr_val, sig->unit);
        }
        else
        {
            shellprintf(" ***δ����***\r\n");
        }
    }
}

static inline void ft_disp_einf(const ft_engin_t *engin)
{
    static const ft_disp_t disp_einf[] =
    {
        {"����״̬", member_offset(ft_engin_t, state_tbl), str_engin_state},
        {"����ת��", -1, 0},
        {"ȼ������", -1, 0},
    };

    int i;

    for (i = 0; i < FT_EINF_MAX; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", disp_einf[i].name);

        if ((sig = dbc_get_signal_from_id(engin->info[i])) != NULL)
        {
            shellprintf("     %-40s ����ֵ: %-16.6lf %-8s", sig->name, sig->curr_val, sig->unit);

            if (disp_einf[i].trans >= 0)
            {
                uint8_t *trans_tbl = (uint8_t *)engin + disp_einf[i].trans;
                uint8_t trans_val = trans_tbl[(uint8_t)(sig->curr_val)];

                shellprintf(" ת��ֵ: %s(0x%02X)", disp_einf[i].strfunc(trans_val), trans_val);
            }
        }
        else
        {
            shellprintf("     ***δ����***");
        }

        shellprintf("\r\n");
    }

    shellprintf(" |-[ת �� ��]\r\n");

    shellprintf(" |  |-[����״̬]:  ����ֵ      ת��ֵ\r\n");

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
        "�¶Ȳ��챨��",
        "��ظ��±���",
        "��ع�ѹ����",
        "���Ƿѹ����",
        "SOC ���ͱ���",
        "�����ѹ����",
        "����Ƿѹ����",
        "SOC ���߱���",
        "SOC ���䱨��",
        "���ƥ�䱨��",
        "������챨��",
        "��Ե�쳣����",
        "DCDC�¶ȱ���",
        "�ƶ�ϵͳ����",
        "DCDC״̬����",
        "MCU �¶ȱ���",
        "��ѹ��������",
        "����¶ȱ���",
        "��ع��䱨��",
        "�����ѹ������һ��(��̬)",
        "�ŵ�������޶���",
        "�ŵ������������",
        "��ص��±���",
        "�¶Ȳ�����һ��",
        "BMS��ѹ�����ѹ�쳣����(���͹���)",
        "BMS��ѹ�����ѹ�쳣����(���߹���)",
		"���Ȼ�·����һ��",
		"MSD��·����",
		"�ܸ��̵�����·����",
		"ֱ���������¶ȹ���",
		"Ԥ��̵���/Ԥ������·",
		"�Ӱ嵥���ѹ�ɼ����϶���",
		"�Ӱ��¶Ȳɼ�����һ��",
		"���Ȼ�·���϶���",
		"�����ѹ���߶���",
		"�ܵ�ѹ���߶���",
		"�¶ȹ���һ��",
		"��Ե����һ��",
		"����/Ԥ��Ӵ���ճ��",
		"�ܸ��̵���ճ��",
		"��������������",
		"����VCU���Ľ��ճ�ʱ",
		"�ӿذ�ͨѶ����",
		"�Ӱ��¶Ȳɼ����϶���",
		"������NTC����",
		"CC2����",
		"���CANͨѶ����",
		"����Ĥ�Ӵ������϶�·����",
		"OBC���Ľ��ճ�ʱ",
		"�ܵ�ѹ��������",
		"���ȽӴ���ճ��3������",
	    "���������ޱ���3��",
        "�������ع��ű���",
        "�����ѹ��������",
        "��ذ����ֱ���",
        "��ѹ���ص�ѹ��",
		"MCU RollingCounter�쳣	",
		"BMS RollingCounter�쳣	",
		"DCDC RollingCounter�쳣",
		"DCDC���Ľ��ճ�ʱ",
		"�ƶ�MCU RollingCounter�쳣	",
		"ת��MCU RollingCounter�쳣",
		"ת��MCU���Ľ��ճ�ʱ",
		"ABS RollingCounter�쳣	",
		"ABS���Ľ��ճ�ʱ",
		"ABS�ڵ㶪ʧ",
		"HTCU RollingCounter�쳣",
		"HTCU���Ľ��ճ�ʱ",
		"FCU RollingCounter�쳣	",
		"FCU���Ľ��ճ�ʱ",
		"TCU RollingCounter�쳣	",
		"TCU���Ľ��ճ�ʱ",
		"BMS�����ź�����ͨ����·",
		"BCU/BMS�����ź�����ͨ���Ե�Դ��·",
		"BCU/BMS�����ź�����ͨ���Եض�·",
		"���ٷ��ȼ̵�������ͨ���Եض�·",
		"���ٷ��ȼ̵�������ͨ���Ե�Դ��·",
		"���ٷ��ȼ̵�������ͨ����·",
		"��ȴˮ�ü̵�������ͨ���Եض�·",
		"��ȴˮ�ü̵�������ͨ���Ե�Դ��·",
		"��ȴˮ�ü̵�������ͨ���Ե�Դ��·",
	    "���ٷ��ȼ̵�������ͨ����·",
        "���ٷ��ȼ̵�������ͨ���Ե�Դ��·",
        "���ٷ��ȼ̵�������ͨ���Եض�·",
        "�յ�������׼�����߶Ե�Դ��·����",
        "�յ�������׼�����߶Եض�·����",
		"�յ�������׼�����߿�·����",
		"PTC���Ƽ̵�������ͨ����·",
		"PTC���Ƽ̵�������ͨ���Ե�Դ��·",
		"PTC���Ƽ̵�������ͨ���Եض�·",
		"����̤�崫�����ź�1�����߶Եض�·",
		"����̤�崫�����ź�1�����߶Ե�Դ��·",
		"����̤�崫�����ź�2�����߶Եض�·",
		"����̤�崫�����ź�2�����߶Ե�Դ��·",
		"�յ��¶ȴ������Ե�Դ��·",
		"�յ��¶ȴ������Եض�·",
		"����ѹ���������Ե�Դ��·",
		"����ѹ���������Եض�·",
		"VCU BCAN BUSOFF����",
		"�߱�����оƬ(U702)����",
		"�߱�����оƬ(U702)����	",
		"�����������Դ��ѹǷѹ����",
		"�����������Դ��ѹ��ѹ����",
		"��ѹ���ص�ѹ��",
		"��λ����",
		"MCU���Ľ��ճ�ʱ",
		"BMS���Ľ��ճ�ʱ",
		"DCDC�ڵ㶪ʧ",
		"�ƶ�MCU���Ľ��ճ�ʱ",
		"�ƶ�MCU�ڵ㶪ʧ",
		"ת��MCU�ڵ㶪ʧ",
		"HTCU�ڵ㶪ʧ",
        "FCU�ڵ㶪ʧ",
        "TCU�ڵ㶪ʧ",
        "DCDC��������߶Ե�Դ��·��·����",
        "DCDC��������߶Եض�·����¹���",
		"PEU_RUN�繩�绽�Ѽ̵���(�������������ʹ���ź�)����ͨ����·",
		"PEU_RUN�繩�绽�Ѽ̵���(�������������ʹ���ź�)����ͨ���Ե�Դ��·",
		"PEU_RUN�繩�绽�Ѽ̵���(�������������ʹ���ź�)����ͨ���Եض�·",
		"��ձü̵�������ͨ����·",
		"��ձü̵�������ͨ���Ե�Դ��·",
		"��ձü̵�������ͨ���Եض�·",
		"��նȴ������źŶԵ�Դ��·",
		"��նȴ������źŶԵض�·",
		"��ձ�©������",
		"��ձó�ʱ����",
		"��ձ�ʧЧ����",
		"����©������",
		"���ñó�ʱ����",
		"���ñ�ʧЧ����",
		"MVCU�����ԴоƬ����",
		"��·����λ���ź�ͬ��У�����",
		"BMS�ڵ㶪ʧ",
		"��оƬ�����ԴǷѹ����",
		"��оƬ�����Դ��ѹ����",
		"MVCU�����ԴоƬwatchdog����",
		"MCU�ڵ㶪ʧ",
		"�����ѹ����",
		"����Ƿѹ����",
		"�����ѹ����",
		"���Ƿѹ����",
        "�����������",
        "�����������",
        "�������¹���",
        "�����·����",
		"DC/DCӲ������",
		"ͨѶ��ʱ",
		"�ڲ�ͨѶ����",
		"MCUĸ�߹�ѹ����_1��",
		"MCUĸ��Ƿѹ����_1��",
		"�����ٹ���",
		"MCU�����ŵ�ʧ�ܹ���",
		"���������ƽ�����",
		"IGBT������·��������(U��)_2��",
		"IGBT������·��������(V��)_2��",
		"IGBT������·��������(W��)_2��",
		"MCUĸ�߹�ѹ����_2��",
		"MCUĸ��Ƿѹ����_2��",
		"IGBT���¹���_2��",
		"����������¹���_2��",
		"�����ٹ���_2��",
		"MCU_BUSOFF����_2��",
		"MCU����ʱ����",
		"VCU�ڵ㶪ʧ",
		"MCU_EEPROM����",
		"��ת����",
		"��Ƶ�����ر���",
		"������ع���",
		"�����ٹ���_1��",
		"U�������������λ����",
		"V�������������λ����",
        "W�������������λ����",
        "IGBT������·��������(U��)_3��",
        "IGBT������·��������(V��)_3��",
        "IGBT������·��������(W��)_3��",
		"ĸ�ߵ�����������λ����",
		"MCUĸ�߹�������",
		"MCU�����ѹ�Ͽ�����",
		"MCUĸ�߹�ѹ����",
		"MCUĸ�߹�ѹ����_3��",
		"IGBT���¹���_3��",
		"Ť��ʧ�ع���",
		"����������¹���_3��",
		"�����ٹ���_3��",
		"IGBTӲ��������",
		"IGBTӲ����ѹ������",
		"MCU���5V��ѹ����",
		"MCU��ѹ�����Դ����",
		"MCU_BUSOFF����_3��",
		"MCUĸ��Ƿѹ����_3��",
		"MCUоƬ�������жϹ���",
		"MCU�ϵ��Լ����",
		"�����ѧϰ����",
		"�����������",
		"�����Ӳ������������",
		"IGBT�¶ȴ�������·���·����",
		"����¶ȴ�������·���·����",
		"MCU�����������",
		"MCU����",      
    };

    for (i = 0; i < 19; i++)
    {
        const dbc_sig_t *sig;

        shellprintf(" |-[%s]:", wstr[i]);

        if ((sig = dbc_get_signal_from_id(warn[i])) != NULL)
        {
            shellprintf(" %-40s ����ֵ: %-16.6lf %-8s\r\n", sig->name, sig->curr_val, sig->unit);
        }
        else
        {
            shellprintf(" ***δ����***\r\n");
        }
    }
}

static inline void ft_disp_custom_winf(int warn[][FT_CUSTOM_MAX_WARN_INFO])
{
    int i, j, subsys;
    static const char *wsubsys[4] = 
    {
        "�ɳ�索��װ��",
        "�������",
        "������",
        "��������"
    };

    static const char *wlevel[3] = 
    {
        "�ȼ�1����",
        "�ȼ�2����",
        "�ȼ�3����"
    };
    
    static const char *wstr[][FT_CUSTOM_MAX_WARN_INFO] =
    {
        {
        "�����ѹ���߶���",
        "�����ѹ��������",
        "�����ѹ������һ������̬��",
        "�ܵ�ѹ���߶���",
        "�ܵ�ѹ��������",
        "����¶ȹ���һ��",
        "�¶Ȳ�����һ��",
        "��Ե����һ��",
        "VCU���Ľ��ճ�ʱ",
        "OBC���Ľ��ճ�ʱ",
        "�ӿذ�ͨѶ����",
        "���CANͨѶ����",
        "���Ȼ�·����һ��",
        "���Ȼ�·���϶���",
        "���ȽӴ���ճ����������",
        "CC2����",
        "ֱ���������¶ȹ���",
        "����/Ԥ��Ӵ���ճ��",
        "�ܸ��̵���ճ��",
        "��������������",
        "MSD��·����",
        "�ܸ��̵�����·����",
        "Ԥ��̵�����·",
        "�Ӱ嵥���ѹ�ɼ����϶���",
        "�Ӱ��¶Ȳɼ�����һ��",
        "�Ӱ��¶Ȳɼ����϶���"
        },
        {
        "�����Ӳ������������",
        "���������ƽ�����",
        "U�������������λ����",
        "V�������������λ����",
        "W�������������λ����",
        "IGBT������·��������(U��)_3��",
        "IGBT������·��������(V��)_3��",
        "IGBT������·��������(W��)_3��",
        "IGBT������·��������(U��)_2��",
        "IGBT������·��������(V��)_2��",
        "IGBT������·��������(W��)_2��",
        "ĸ�ߵ�����������λ����",
        "MCUĸ�߹�������",
        "MCU�����ѹ�Ͽ�����",
        "MCUĸ�߹�ѹ���ϣ���ѹ�������ϣ�",
        "MCUĸ�߹�ѹ����_3��",
        "MCUĸ�߹�ѹ����",
        "MCUĸ��Ƿѹ����_3��",
        "MCUĸ��Ƿѹ����",
        "IGBT�¶ȴ�������·���·����",
        "IGBT���¹���_3��",
        "IGBT���¹���_2��",
        "Ť��ʧ�ع���",
        "����¶ȴ�������·���·����",
        "����������¹���_3��",
        "����������¹���_2��",
        "MCU�����������",
        "�����ٹ���_3��",
        "�����ٹ���_2��",
        "�����ٹ���",
        "IGBTӲ��������",
        "IGBTӲ����ѹ������",
        "MCU���5V��ѹ����",
        "MCU��ѹ�����Դ����",
        "MCU_BUSOFF����_3��",
        "MCU_BUSOFF����_2��",
        "MCU����ʱ����",
        "VCU�ڵ㶪ʧ",
        "MCU_EEPROM����",
        "��ת����",
        "MCU�����ŵ�ʧ�ܹ���",
        "MCUоƬ�������жϹ���",
        "MCU�ϵ��Լ����",
        "�����ѧϰ����",
        "�����������",
        "��Ƶ�����ر���",
        "������ع���",
        "�����ٹ���_1��(�궨�ã�"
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
                        shellprintf("   %-40s(idx:%02x) ����ֵ: %-16.6lf %-8s sigid:%d\r\n", sig->name, j, sig->curr_val, sig->unit, warn[subsys * 3 + i][j]);
                    }
                    else
                    {
                        shellprintf("   ***δ����***\r\n");
                    }
                }
            }
        }
    }
}

#endif
