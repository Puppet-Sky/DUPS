/*
 * Copyright (c) 2006-2021, RT-Thread Development Team
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Change Logs:
 * Date           Author       Notes
 * 2023-11-21     18197       the first version
 */
#ifndef APPLICATIONS_POWER_BOARD_H_
#define APPLICATIONS_POWER_BOARD_H_


rt_err_t power_board_alarm_state_update(ALARM_e AlarmID, Alarm_Flag_e Flag);
rt_err_t modbus_maintainous_discharge_control(FunctionalState State);
Power_Board_e get_power_board_status(void);
FlagStatus    get_maintain_discharge_flag(void);
void update_acb_acstatus(uint8_t Flag1, uint8_t Flag2);
#endif /* APPLICATIONS_POWER_BOARD_H_ */
