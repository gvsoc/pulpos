// SPDX-FileCopyrightText: 2026 ETH Zurich, University of Bologna and EssilorLuxottica SAS
//
// SPDX-License-Identifier: Apache-2.0
//
// Authors: Germain Haugou (germain.haugou@gmail.com)

// Registers of the MAGIA v4 tile (gvsoc/pulp pulp/chips/magia_v4/Readme.md),
// for C and assembly.

#pragma once

// Character output of the testbench
#define MAGIA_STDOUT                 0xFFFF0004

// Control registers of the cluster (tile_ctrl)
#define MAGIA_CLUSTER_CTRL           0x1740
#define MAGIA_CLUSTER_FETCH_EN       (MAGIA_CLUSTER_CTRL + 0x00)
#define MAGIA_CLUSTER_BINARY         (MAGIA_CLUSTER_CTRL + 0x04)
#define MAGIA_CLUSTER_DONE           (MAGIA_CLUSTER_CTRL + 0x08)
#define MAGIA_CLUSTER_START          (MAGIA_CLUSTER_CTRL + 0x14)
#define MAGIA_CLUSTER_READY          (MAGIA_CLUSTER_CTRL + 0x18)

// Event unit of the control core, its direct link
#define MAGIA_FC_EU                  0x0700
#define MAGIA_FC_EU_MASK_AND         (MAGIA_FC_EU + 0x04)
#define MAGIA_FC_EU_MASK_OR          (MAGIA_FC_EU + 0x08)
#define MAGIA_FC_EU_EVENT_WAIT       (MAGIA_FC_EU + 0x38)
#define MAGIA_FC_EU_EVENT_WAIT_CLEAR (MAGIA_FC_EU + 0x3C)
// Event of the control core pulsed by CLUSTER_DONE
#define MAGIA_FC_EVENT_CLUSTER_DONE  12

// Event unit of the cluster, the direct link of each core (the layout of the
// PULP cluster event unit)
#define MAGIA_CL_EU                  0x1900
#define MAGIA_CL_EU_MASK_AND         (MAGIA_CL_EU + 0x04)
#define MAGIA_CL_EU_MASK_OR          (MAGIA_CL_EU + 0x08)
#define MAGIA_CL_EU_EVENT_WAIT_CLEAR (MAGIA_CL_EU + 0x3C)
#define MAGIA_CL_EU_DISPATCH_FIFO    (MAGIA_CL_EU + 0x80)
#define MAGIA_CL_EU_DISPATCH_TEAM    (MAGIA_CL_EU + 0x84)
#define MAGIA_CL_EU_BARRIER          (MAGIA_CL_EU + 0x200)
#define MAGIA_CL_EU_BARRIER_TRIGGER_MASK (MAGIA_CL_EU_BARRIER + 0x00)
#define MAGIA_CL_EU_BARRIER_TARGET_MASK  (MAGIA_CL_EU_BARRIER + 0x0C)
#define MAGIA_CL_EU_BARRIER_WAIT_CLEAR   (MAGIA_CL_EU_BARRIER + 0x1C)
// Events of the cluster cores: barrier, dispatch, and CLUSTER_START on core 0
#define MAGIA_CL_EVENT_BARRIER       16
#define MAGIA_CL_EVENT_DISPATCH      18
#define MAGIA_CL_EVENT_START         13
