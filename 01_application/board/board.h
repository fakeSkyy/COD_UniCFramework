/**
 * @file board.h
 * @author Gao Xing
 * @date 2026/8/6
 * @version 1.0
 */

#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

typedef struct CAN_Instance_s CAN_Instance_s;

/* Every translation unit must use the same board declaration list. */
#ifndef BOARD_PERIPHERALS_FILE
#define BOARD_PERIPHERALS_FILE "board_peripherals.def"
#endif

/**
 * @brief Which CAN peripheral a node belongs to.
 *
 * Adding a bus is two edits that must agree: an enumerator here, and a row in
 * board_<chip>.c's handle_of table. A _Static_assert in that file compares the
 * table's length against BOARD_CAN_COUNT, so a mismatch stops the build rather
 * than producing a selector with no handle behind it.
 *
 * Only the buses actually wired are listed. FDCAN3 exists on this part and CubeMX
 * initialises it, but an enumerator for a connector nothing is plugged into only
 * invites a node to be created on it.
 */
typedef enum
{
    BOARD_CAN1 = 0, /**< FDCAN1. */
    BOARD_CAN2,     /**< FDCAN2; receives on FIFO 1, see board_<chip>.c. */

    BOARD_CAN_COUNT /**< Number of buses; not a selector. */
} Board_CANBus_e;

/**
 * @brief Initialize the board: bring up every peripheral instance.
 *
 * Call during single-threaded startup, after the CubeMX MX_*_Init() functions.
 * The first attempt is latched: subsequent calls return the same result without
 * allocating, registering, releasing or reinitializing any device. This function
 * is not thread-safe and must not be called concurrently or from an interrupt.
 * Contexts and successful instances live until reset. After failure, reset the
 * system before trying again; no rollback or runtime destruction is performed.
 * Fixed CAN nodes are bound but not started: register application callbacks,
 * then call PLAT_CAN_Start on their accessors before using the bus.
 *
 * Peripherals come up in declaration-list order, and the
 * first failure stops the rest — so a later entry may rely on an earlier one.
 *
 * @return true when every peripheral came up. On false the accessors for anything
 *         at or after the failure return NULL, and the platform layer does not
 *         NULL-check its hot paths (PLAT_DWT_GetTick dereferences directly), so
 *         continuing turns a configuration mistake into a fault somewhere
 *         unrelated. Treat false as fatal and call Board_FailedDevice() to find
 *         out which one.
 */
bool Board_Init(void);

/**
 * @brief Which peripheral failed to come up.
 *
 * @return Storage name of the first failure exactly as written in
 *         board_peripherals.def, or NULL when Board_Init succeeded. The string is
 *         static.
 */
const char* Board_FailedDevice(void);

/* ========================================================================= */
/*  Accessors                                                                */
/* ========================================================================= */

/* Configuration arguments are unused here: HAL names stay opaque. */
#define BOARD_DEVICE(Class, name, Getter, bind, ...)                                               \
    typedef struct Class##_Instance_s Class##_Instance_s;                                          \
    /** @brief Return the peripheral after successful initialization, otherwise NULL. */           \
    Class##_Instance_s* Board_##Getter(void);
#include BOARD_PERIPHERALS_FILE
#undef BOARD_DEVICE

/**
 * @brief Vendor-neutral CAN node configuration, consumed during creation.
 *
 * All identifiers are standard 11-bit IDs. Equal receive endpoints select one
 * identifier; otherwise the inclusive range is claimed by one node.
 */
typedef struct
{
    Board_CANBus_e bus;
    uint32_t       tx_id;
    uint32_t       rx_id_first;
    uint32_t       rx_id_last;
} Board_CAN_Config_s;

/**
 * @brief Create one CAN node on a board bus.
 *
 * Application-owned nodes use this factory when their IDs/count belong to robot
 * configuration. Fixed nodes may instead use a CAN entry in board_peripherals.def
 * and its generated accessor. Both paths share validation and backend routing;
 * do not register the same receive ID through both paths.
 *
 * The node does not join the bus yet. Register a receive callback with
 * PLAT_CAN_OnReceive first, then call PLAT_CAN_Start: a frame admitted before
 * there is somewhere to deliver it is simply discarded.
 *
 * @par Bus rate and retransmission
 * Both buses run at 1 Mbps with automatic retransmission disabled, so a frame that
 * loses arbitration is dropped rather than retried. That makes the drivers'
 * transmit-failure counters the only signal that the bus is oversubscribed —
 * budget the traffic and watch those counters rather than assuming delivery.
 *
 * @param config Node bus and identifiers. Not retained; stack storage is valid.
 *               Use equal receive endpoints for a single ID. A range's callback
 *               must dispatch on the received ID; no other node may claim an ID
 *               already owned by this node.
 * @return Vendor-neutral handle, or NULL for a NULL configuration, invalid bus,
 *         IDs exceeding 11 bits, an inverted/occupied range or allocation failure.
 */
CAN_Instance_s* Board_CANCreate(const Board_CAN_Config_s* config);

#endif /* BOARD_H */
