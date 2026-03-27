/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file node_ids.h
 * @brief CSP node address assignments for the BAC CubeSat bus.
 *
 * Every node on the CAN bus has a unique CSP address. This file is the
 * single source of truth — included by both MCU firmware and SBC software.
 *
 * Address range: 0-31 (5-bit CSP address space over CAN 2.0B).
 * Address 0 is reserved by libcsp for internal routing.
 */

#ifndef BAC_NODE_IDS_H
#define BAC_NODE_IDS_H

#define BAC_NODE_SBC    1   /**< CM5 Single Board Computer (F Prime)           */
#define BAC_NODE_MCU1   2   /**< STM32F405 MCU-1 carrier board                */
#define BAC_NODE_MCU2   3   /**< STM32F405 MCU-2 carrier board                */
#define BAC_NODE_EPS    4   /**< EPS MCU — PLANNED (no CAN hw on v1r1 board)  */
#define BAC_NODE_GND    16  /**< Ground station (via radio link)              */

#endif /* BAC_NODE_IDS_H */
