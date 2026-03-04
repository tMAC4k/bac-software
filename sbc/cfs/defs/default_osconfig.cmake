# SPDX-License-Identifier: Apache-2.0
#
# BAC CubeSat — OSAL Configuration
#
# Overrides for OSAL defaults.  See osal/default_config.cmake for all options.

# Enable debug printf during development
set(OSAL_CONFIG_DEBUG_PRINTF TRUE)

# Max number of tasks — cFS core + our 6 apps + margin
set(OSAL_CONFIG_MAX_TASKS 32)

# Max number of queues (message pipes)
set(OSAL_CONFIG_MAX_QUEUES 32)

# Max number of file descriptors
set(OSAL_CONFIG_MAX_NUM_OPEN_FILES 32)
