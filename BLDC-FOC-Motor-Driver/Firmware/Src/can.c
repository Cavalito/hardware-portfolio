#include "can.h"

#include "board.h"
#include "gpio.h"
#include "system.h"

/* RAM de mensagens do FDCAN no STM32G4: disposição fixa, em palavras de 32 bits.
   28 filtros padrão, 8 estendidos (2 palavras), duas FIFOs de recepção com
   3 elementos de 18 palavras, 3 eventos (2 palavras) e 3 buffers de envio. */
#define RAM_FILTERS      0U
#define RAM_RX_FIFO0     44U
#define RAM_RX_FIFO1     98U
#define RAM_TX_BUFFERS   158U
#define RAM_WORDS        212U
#define ELEMENT_WORDS    18U
#define RAM              ((volatile uint32_t *)SRAMCAN_BASE)

#define FILTER_DUAL_ID   (1UL << 30)
#define FILTER_TO_FIFO0  (1UL << 27)
#define FILTER_TO_FIFO1  (2UL << 27)
#define REJECT           2UL

#define BUS_OFF_WAIT_MS  100U
#define TX_STALE_MS      50U

static bool running;
static bool recovering;
static uint32_t bus_off_ms;
static uint32_t tx_idle_ms;

static uint32_t dual_filter(uint32_t id1, uint32_t id2, uint32_t fifo)
{
    return FILTER_DUAL_ID | fifo | (id1 << 16) | id2;
}

bool can_init(uint8_t node)
{
    RCC->CCIPR &= ~RCC_CCIPR_FDCANSEL; /* cristal de 16 MHz, sem passar pelo PLL */
    RCC->APB1ENR1 |= RCC_APB1ENR1_FDCANEN;
    (void)RCC->APB1ENR1;

    gpio_write(CAN_STB_PORT, CAN_STB_PIN, 0U);
    system_delay_ms(1U);

    FDCAN1->CCCR = FDCAN_CCCR_INIT;
    if (!system_wait_bits(&FDCAN1->CCCR, FDCAN_CCCR_INIT, FDCAN_CCCR_INIT)) {
        return false;
    }
    FDCAN1->CCCR |= FDCAN_CCCR_CCE;
    FDCAN1->CCCR &= ~FDCAN_CCCR_MODES;

    /* 32 tq por bit: 1 + 27 + 4, amostra em 87,5 %, SJW de 4 tq. */
    FDCAN1->NBTP = ((4UL - 1U) << FDCAN_NBTP_NSJW_Pos) | (0UL << FDCAN_NBTP_NBRP_Pos) |
                   ((27UL - 1U) << FDCAN_NBTP_NTSEG1_Pos) | ((4UL - 1U) << FDCAN_NBTP_NTSEG2_Pos);

    for (uint32_t i = 0U; i < RAM_WORDS; i++) {
        RAM[i] = 0U;
    }
    RAM[RAM_FILTERS] = dual_filter(CANP_ID_COMMAND, CANP_ID_COMMAND + node, FILTER_TO_FIFO0);
    FDCAN1->RXGFC = (2UL << FDCAN_RXGFC_LSS_Pos) | (REJECT << FDCAN_RXGFC_ANFS_Pos) |
                    (REJECT << FDCAN_RXGFC_ANFE_Pos) | FDCAN_RXGFC_RRFS | FDCAN_RXGFC_RRFE;
    FDCAN1->TXBC = 0U; /* fila de envio em ordem */

    gpio_pull(CAN_PORT, CAN_RX_PIN, GPIO_PULL_UP);
    gpio_alternate(CAN_PORT, CAN_RX_PIN, CAN_AF);
    gpio_alternate(CAN_PORT, CAN_TX_PIN, CAN_AF);

    /* A entrada no barramento pede 11 bits recessivos e acontece sozinha. */
    FDCAN1->CCCR &= ~FDCAN_CCCR_INIT;
    tx_idle_ms = system_ms();
    running = true;
    return true;
}

void can_listen(uint8_t node)
{
    if (running) {
        /* Uma palavra só: a troca é atômica para o periférico. */
        const uint32_t id = CANP_ID_MOTION + node;
        RAM[RAM_FILTERS + 1U] = (node == 0U) ? 0U : dual_filter(id, id, FILTER_TO_FIFO1);
    }
}

static void read_element(uint32_t base, uint32_t index, can_frame_t *frame)
{
    const volatile uint32_t *element = &RAM[base + index * ELEMENT_WORDS];
    frame->id = (uint16_t)((element[0] >> 18) & 0x7FFU);
    const uint32_t dlc = (element[1] >> 16) & 0xFU;
    frame->length = (uint8_t)((dlc > 8U) ? 8U : dlc);
    const uint32_t words[2] = {element[2], element[3]};
    for (uint32_t i = 0U; i < 8U; i++) {
        frame->data[i] = (uint8_t)(words[i / 4U] >> (8U * (i % 4U)));
    }
}

bool can_receive(can_frame_t *frame)
{
    if (!running) {
        return false;
    }
    /* O comando vem primeiro. */
    uint32_t status = FDCAN1->RXF0S;
    if ((status & FDCAN_RXFS_FILL) != 0U) {
        const uint32_t index = (status >> FDCAN_RXFS_GET_Pos) & 3U;
        read_element(RAM_RX_FIFO0, index, frame);
        FDCAN1->RXF0A = index;
        return true;
    }
    status = FDCAN1->RXF1S;
    if ((status & FDCAN_RXFS_FILL) != 0U) {
        const uint32_t index = (status >> FDCAN_RXFS_GET_Pos) & 3U;
        read_element(RAM_RX_FIFO1, index, frame);
        FDCAN1->RXF1A = index;
        return true;
    }
    return false;
}

bool can_send(const can_frame_t *frame)
{
    if (!running || ((FDCAN1->CCCR & FDCAN_CCCR_INIT) != 0U)) {
        return false;
    }
    const uint32_t status = FDCAN1->TXFQS;
    if ((status & FDCAN_TXFQS_TFQF) != 0U) {
        return false;
    }
    const uint32_t index = (status >> FDCAN_TXFQS_TFQPI_Pos) & 3U;
    volatile uint32_t *element = &RAM[RAM_TX_BUFFERS + index * ELEMENT_WORDS];

    uint32_t words[2] = {0U, 0U};
    for (uint32_t i = 0U; i < 8U; i++) {
        words[i / 4U] |= (uint32_t)frame->data[i] << (8U * (i % 4U));
    }
    element[0] = (uint32_t)frame->id << 18;
    element[1] = (uint32_t)frame->length << 16;
    element[2] = words[0];
    element[3] = words[1];
    FDCAN1->TXBAR = 1UL << index;
    return true;
}

void can_poll(uint32_t now_ms)
{
    if (!running) {
        return;
    }
    /* Em bus-off o periférico liga INIT sozinho. A volta é pedida após uma pausa,
       e ele ainda espera 129 sequências de 11 bits recessivos. */
    if ((FDCAN1->CCCR & FDCAN_CCCR_INIT) != 0U) {
        if (!recovering) {
            recovering = true;
            bus_off_ms = now_ms;
        } else if ((now_ms - bus_off_ms) >= BUS_OFF_WAIT_MS) {
            recovering = false;
            FDCAN1->CCCR &= ~FDCAN_CCCR_INIT;
        }
    } else {
        recovering = false;
    }

    /* Sem outro nó para confirmar, os quadros antigos são descartados. */
    const uint32_t pending = FDCAN1->TXBRP;
    if (pending == 0U) {
        tx_idle_ms = now_ms;
    } else if ((now_ms - tx_idle_ms) >= TX_STALE_MS) {
        FDCAN1->TXBCR = pending;
        tx_idle_ms = now_ms;
    }
}

bool can_bus_off(void)
{
    return running && ((FDCAN1->PSR & FDCAN_PSR_BO) != 0U);
}
