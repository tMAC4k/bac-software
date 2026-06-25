/* SPDX-License-Identifier: Apache-2.0 */

#ifndef BAC_SERVICES_PARAM_H
#define BAC_SERVICES_PARAM_H

/**
 * Start the parameter-read server on BAC_PORT_PARAM. The SBC sends a
 * bac_param_req (param_id) and the EPS replies with a bac_param_resp carrying
 * the current value, so ground can read back the EPS configuration (thresholds,
 * intervals) and a few runtime values (mode, rail state, uptime). Read-only.
 */
void bac_param_server_start(void);

#endif /* BAC_SERVICES_PARAM_H */
