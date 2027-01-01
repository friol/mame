// license:BSD-3-Clause
// copyright-holders:friol
/**********************************************************************

    SGI IOC3 I/O controller

    A PCI device combining 10/100 ethernet, two serial ports, a parallel
    port, PS/2 keyboard and mouse, a MicroLAN master, general purpose I/O
    pins and an 8-bit generic bus.

    Sources:
    - Linux arch/mips/include/asm/sn/ioc3.h, drivers/net/ethernet/sgi/ioc3-eth.c
    - OpenBSD sys/arch/sgi/pci/iocreg.h, sys/arch/sgi/dev/iockbc.c
    - IP30 PROM

    TODO:
    - parallel port
    - serial port DMA timers and modem status
    - interrupt output timer
    - ethernet address filtering, checksum and error conditions

**********************************************************************/

#include "emu.h"
#include "ioc3.h"

#include "bus/pc_kbd/keyboards.h"
#include "bus/rs232/rs232.h"

#include "hashing.h"

#include <bit>

#define LOG_REG   (1U << 1)
#define LOG_ENET  (1U << 2)
#define LOG_PS2   (1U << 3)
#define LOG_SIO   (1U << 4)

#define VERBOSE  (0)
#include "logmacro.h"

DEFINE_DEVICE_TYPE(SGI_IOC3, sgi_ioc3_device, "sgi_ioc3", "SGI IOC3")

enum ioc3_reg : unsigned
{
	PCI_ID      = 0x000 >> 2,
	PCI_SCR     = 0x004 >> 2,
	PCI_REV     = 0x008 >> 2,
	PCI_LAT     = 0x00c >> 2,
	PCI_ADDR    = 0x010 >> 2,
	PCI_ERR_L   = 0x014 >> 2,
	PCI_ERR_H   = 0x018 >> 2,
	SIO_IR      = 0x01c >> 2,
	SIO_IES     = 0x020 >> 2,
	SIO_IEC     = 0x024 >> 2,
	SIO_CR      = 0x028 >> 2,
	INT_OUT     = 0x02c >> 2,
	MCR         = 0x030 >> 2,
	GPCR_S      = 0x034 >> 2,
	GPCR_C      = 0x038 >> 2,
	GPDR        = 0x03c >> 2,
	GPPR0       = 0x040 >> 2,
	GPPR8       = 0x060 >> 2,
	KM_CSR      = 0x09c >> 2,
	K_RD        = 0x0a0 >> 2,
	M_RD        = 0x0a4 >> 2,
	K_WD        = 0x0a8 >> 2,
	M_WD        = 0x0ac >> 2,
	SBBR_H      = 0x0b0 >> 2,
	SBBR_L      = 0x0b4 >> 2,
	SSCR_A      = 0x0b8 >> 2,
	STPIR_A     = 0x0bc >> 2,
	STCIR_A     = 0x0c0 >> 2,
	SRPIR_A     = 0x0c4 >> 2,
	SRCIR_A     = 0x0c8 >> 2,
	SRTR_A      = 0x0cc >> 2,
	SHADOW_A    = 0x0d0 >> 2,
	SSCR_B      = 0x0d4 >> 2,
	SHADOW_B    = 0x0ec >> 2,
	EMCR        = 0x0f0 >> 2,
	EISR        = 0x0f4 >> 2,
	EIER        = 0x0f8 >> 2,
	ERCSR       = 0x0fc >> 2,
	ERBR_H      = 0x100 >> 2,
	ERBR_L      = 0x104 >> 2,
	ERBAR       = 0x108 >> 2,
	ERCIR       = 0x10c >> 2,
	ERPIR       = 0x110 >> 2,
	ERTR        = 0x114 >> 2,
	ETCSR       = 0x118 >> 2,
	ERSR        = 0x11c >> 2,
	ETCDC       = 0x120 >> 2,
	EBIR        = 0x124 >> 2,
	ETBR_H      = 0x128 >> 2,
	ETBR_L      = 0x12c >> 2,
	ETCIR       = 0x130 >> 2,
	ETPIR       = 0x134 >> 2,
	EMAR_H      = 0x138 >> 2,
	EMAR_L      = 0x13c >> 2,
	EHAR_H      = 0x140 >> 2,
	EHAR_L      = 0x144 >> 2,
	MICR        = 0x148 >> 2,
	MIDR_R      = 0x14c >> 2,
	MIDR_W      = 0x150 >> 2,
};

// offsets of the serial port registers
static constexpr unsigned SERIAL_REGS = SSCR_B - SSCR_A;

enum sio_ir_mask : u32
{
	SIO_IR_SA_TX_MT    = 0x0000'0001,
	SIO_IR_SA_RX_FULL  = 0x0000'0002,
	SIO_IR_SA_RX_HIGH  = 0x0000'0004,
	SIO_IR_SA_RX_TIMER = 0x0000'0008,
	SIO_IR_SA_INT      = 0x0000'0040,
	SIO_IR_SA_TX_EXPL  = 0x0000'0080,
	SIO_IR_SB_INT      = 0x0000'8000,
	SIO_IR_KBD_INT     = 0x0040'0000,
};
static constexpr unsigned SIO_IR_SHIFT = 9; // between ports

static constexpr u32 SIO_CR_ARB_DIAG_IDLE = 0x0040'0000;

static constexpr u32 SSCR_RX_THRESHOLD = 0x0000'01ff;
static constexpr u32 SSCR_RX_DRAIN     = 0x0800'0000;
static constexpr u32 SSCR_DMA_EN       = 0x1000'0000;
static constexpr u32 SSCR_DMA_PAUSE    = 0x2000'0000;
static constexpr u32 SSCR_PAUSE_STATE  = 0x4000'0000;
static constexpr u32 SSCR_RESET        = 0x8000'0000;
static constexpr u32 SRCIR_ARM         = 0x8000'0000;

static constexpr u32 GPCR_MLAN_EN      = 0x0020'0000;

enum km_csr_mask : u32
{
	KM_CSR_K_WRT_PEND  = 0x0000'0001,
	KM_CSR_K_DATA      = 0x0000'0010,
	KM_CSR_K_CLK       = 0x0000'0020,
	KM_CSR_K_PULL_DATA = 0x0000'0040,
	KM_CSR_K_PULL_CLK  = 0x0000'0080,
	KM_CSR_K_SM_IDLE   = 0x0000'4000,

	KM_CSR_WM          = 0x00fc'3cc0,
};

static constexpr u32 KM_RD_OFLO    = 0x1000'0000;
static constexpr u32 KM_RD_VALID_0 = 0x8000'0000;

enum emcr_mask : u32
{
	EMCR_PADEN    = 0x0000'0004,
	EMCR_RXOFF    = 0x0000'01f8,
	EMCR_BUFSIZ   = 0x0000'1000,
	EMCR_TXDMAEN  = 0x0000'2000,
	EMCR_TXEN     = 0x0000'4000,
	EMCR_RXDMAEN  = 0x0000'8000,
	EMCR_RXEN     = 0x0001'0000,
	EMCR_LOOPBACK = 0x0002'0000,
	EMCR_ARB_IDLE = 0x0020'0000,
	EMCR_RST      = 0x8000'0000,
};
enum eisr_mask : u32
{
	EISR_RXTIMERINT  = 0x0000'0001,
	EISR_RXTHRESHINT = 0x0000'0002,
	EISR_RXOFLO      = 0x0000'0004,
	EISR_TXEMPTY     = 0x0001'0000,
	EISR_TXEXPLICIT  = 0x0040'0000,
};
enum etxd_mask : u32
{
	ETXD_BYTECNT      = 0x0000'07ff,
	ETXD_INTWHENDONE  = 0x0000'1000,
	ETXD_D0V          = 0x0001'0000,
	ETXD_B1V          = 0x0002'0000,
	ETXD_B2V          = 0x0004'0000,
};
static constexpr u32 ETCIR_IDLE    = 0x8000'0000;
static constexpr u32 ERPIR_ARM     = 0x8000'0000;
static constexpr u32 ERXBUF_V      = 0x8000'0000;
static constexpr u32 ERXBUF_GOODPKT = 0x4000'0000;

static constexpr unsigned TX_BUF_SIZE = 0x1000;
static constexpr unsigned PHY_ADDRESS = 1;

sgi_ioc3_device::sgi_ioc3_device(const machine_config &mconfig, const char *tag, device_t *owner, u32 clock)
	: pci_device(mconfig, SGI_IOC3, tag, owner, clock)
	, device_network_interface(mconfig, *this, 12'500'000)
	, m_bridge(*this, finder_base::DUMMY_TAG)
	, m_nic(*this, finder_base::DUMMY_TAG)
	, m_uart(*this, "uart%c", 'a')
	, m_ps2(*this, { "ps2_kbd", "ps2_mouse" })
	, m_enet_int_cb(*this)
	, m_sio_int_cb(*this)
	, m_gpio_in_cb(*this, 1)
	, m_gpio_out_cb(*this)
	, m_bytebus_in_cb(*this, 0xff)
	, m_bytebus_out_cb(*this)
	, m_slot(0)
{
	set_ids(0x10a90003, 0x01, 0xff0000, 0);
}

void sgi_ioc3_device::device_add_mconfig(machine_config &config)
{
	NS16550(config, m_uart[0], DERIVED_CLOCK(1, 9));
	NS16550(config, m_uart[1], DERIVED_CLOCK(1, 9));

	rs232_port_device &porta(RS232_PORT(config, "porta", default_rs232_devices, nullptr));
	rs232_port_device &portb(RS232_PORT(config, "portb", default_rs232_devices, nullptr));

	m_uart[0]->out_int_callback().set(FUNC(sgi_ioc3_device::uart_int_w<0>));
	m_uart[0]->out_tx_callback().set(porta, FUNC(rs232_port_device::write_txd));
	m_uart[0]->out_dtr_callback().set(porta, FUNC(rs232_port_device::write_dtr));
	m_uart[0]->out_rts_callback().set(porta, FUNC(rs232_port_device::write_rts));
	porta.rxd_handler().set(m_uart[0], FUNC(ns16550_device::rx_w));
	porta.cts_handler().set(m_uart[0], FUNC(ns16550_device::cts_w));
	porta.dcd_handler().set(m_uart[0], FUNC(ns16550_device::dcd_w));

	m_uart[1]->out_int_callback().set(FUNC(sgi_ioc3_device::uart_int_w<1>));
	m_uart[1]->out_tx_callback().set(portb, FUNC(rs232_port_device::write_txd));
	m_uart[1]->out_dtr_callback().set(portb, FUNC(rs232_port_device::write_dtr));
	m_uart[1]->out_rts_callback().set(portb, FUNC(rs232_port_device::write_rts));
	portb.rxd_handler().set(m_uart[1], FUNC(ns16550_device::rx_w));
	portb.cts_handler().set(m_uart[1], FUNC(ns16550_device::cts_w));
	portb.dcd_handler().set(m_uart[1], FUNC(ns16550_device::dcd_w));

	// MAME only enables the first keyboard in tag order: these tags sort after
	// the serial ports, so that a serial terminal gets the keyboard by default
	PC_KBDC(config, m_ps2[0], pc_at_keyboards, STR_KBD_MICROSOFT_NATURAL);
	m_ps2[0]->out_clock_cb().set(FUNC(sgi_ioc3_device::ps2_clock_w<0>));
	m_ps2[0]->out_data_cb().set(FUNC(sgi_ioc3_device::ps2_data_w<0>));

	PC_KBDC(config, m_ps2[1], ps2_mice, STR_HLE_PS2_MOUSE);
	m_ps2[1]->out_clock_cb().set(FUNC(sgi_ioc3_device::ps2_clock_w<1>));
	m_ps2[1]->out_data_cb().set(FUNC(sgi_ioc3_device::ps2_data_w<1>));
}

void sgi_ioc3_device::device_start()
{
	pci_device::device_start();

	add_map(0x100000, M_MEM, FUNC(sgi_ioc3_device::mem_map));
	intr_pin = 1;

	m_ssram = make_unique_clear<u32[]>(0x40000 / 4);
	m_tx_buf = make_unique_clear<u8[]>(TX_BUF_SIZE);

	m_serial_timer = timer_alloc(FUNC(sgi_ioc3_device::serial_dma), this);
	for (ps2_port &port : m_port)
	{
		port = {};
		port.timer = timer_alloc(FUNC(sgi_ioc3_device::ps2_timer), this);
		port.clock = port.data = 1;
	}

	std::fill(std::begin(m_reg), std::end(m_reg), 0);
	std::fill(std::begin(m_sio_reg), std::end(m_sio_reg), 0);
	m_sio_ir = 0;

	save_item(NAME(m_reg));
	save_item(NAME(m_sio_ir));
	save_item(NAME(m_sio_ie));
	save_item(NAME(m_gpcr));
	save_item(NAME(m_gpdr));
	save_item(NAME(m_sio_reg));
	save_pointer(NAME(m_ssram), 0x40000 / 4);
	save_item(STRUCT_MEMBER(m_port, rx));
	save_item(STRUCT_MEMBER(m_port, rx_count));
	save_item(STRUCT_MEMBER(m_port, shift));
	save_item(STRUCT_MEMBER(m_port, bits));
	save_item(STRUCT_MEMBER(m_port, state));
	save_item(STRUCT_MEMBER(m_port, clock));
	save_item(STRUCT_MEMBER(m_port, data));
	save_item(NAME(m_rx_armed));
	save_item(NAME(m_phy_bmcr));
	save_item(NAME(m_phy_anar));
	save_pointer(NAME(m_tx_buf), TX_BUF_SIZE);
	save_item(NAME(m_tx_busy));
	save_item(NAME(m_tx_intr));
	save_item(NAME(m_rx_count));
}

void sgi_ioc3_device::device_reset()
{
	pci_device::device_reset();

	std::fill(std::begin(m_reg), std::end(m_reg), 0);
	m_sio_ie = 0;
	m_sio_ir &= SIO_IR_SA_INT | SIO_IR_SB_INT;
	m_gpcr = 0;
	m_gpdr = 0x1ff;

	for (unsigned i = 0; i < 2; i++)
	{
		ps2_port &port = m_port[i];

		port.timer->enable(false);
		port.rx = 0;
		port.rx_count = 0;
		port.bits = 0;
		port.state = PS2_IDLE;

		m_ps2[i]->clock_write_from_mb(1);
		m_ps2[i]->data_write_from_mb(1);

		serial_reset(i);
	}

	m_phy_bmcr = 0x3000;
	m_phy_anar = 0x01e1;

	enet_reset();
	update_sio_int();
	enet_int();
	m_serial_timer->enable(false);
}

void sgi_ioc3_device::config_map(address_map &map)
{
	pci_device::config_map(map);

	map(0x0c, 0x0f).lrw32(
			NAME([this] () { return m_reg[PCI_LAT]; }),
			NAME([this] (u32 data) { m_reg[PCI_LAT] = data & 0xff00; }));
	map(0x14, 0x3b).lr32(NAME([this] (offs_t offset) { return offset < 2 ? m_reg[PCI_ERR_L + offset] : 0; }));
}

/*
 * Addresses are as seen from PCI. The big endian processor finds the
 * registers narrower than 32 bits in the opposite byte lanes, that is the
 * 16550 registers appear there in their natural order.
 */
void sgi_ioc3_device::mem_map(address_map &map)
{
	map(0x00000, 0x00153).rw(FUNC(sgi_ioc3_device::reg_r), FUNC(sgi_ioc3_device::reg_w));
	map(0x20000, 0x2016f).rw(FUNC(sgi_ioc3_device::sio_r), FUNC(sgi_ioc3_device::sio_w));
	map(0x20170, 0x20177).rw(FUNC(sgi_ioc3_device::uart_r<1>), FUNC(sgi_ioc3_device::uart_w<1>));
	map(0x20178, 0x2017f).rw(FUNC(sgi_ioc3_device::uart_r<0>), FUNC(sgi_ioc3_device::uart_w<0>));
	map(0x40000, 0x7ffff).rw(FUNC(sgi_ioc3_device::ssram_r), FUNC(sgi_ioc3_device::ssram_w));
	map(0x80000, 0x9ffff).rw(FUNC(sgi_ioc3_device::bytebus_r<0>), FUNC(sgi_ioc3_device::bytebus_w<0>));
	map(0xa0000, 0xbffff).rw(FUNC(sgi_ioc3_device::bytebus_r<1>), FUNC(sgi_ioc3_device::bytebus_w<1>));
	map(0xc0000, 0xdffff).rw(FUNC(sgi_ioc3_device::bytebus_r<2>), FUNC(sgi_ioc3_device::bytebus_w<2>));
	map(0xe0000, 0xfffff).rw(FUNC(sgi_ioc3_device::bytebus_r<3>), FUNC(sgi_ioc3_device::bytebus_w<3>));
}

u32 sgi_ioc3_device::reg_r(offs_t offset)
{
	switch (offset)
	{
	case PCI_ID:
		return (u32(device_r()) << 16) | vendor_r();
	case PCI_SCR:
		return (u32(status_r()) << 16) | command_r();
	case PCI_REV:
		return class_rev_r();
	case PCI_ADDR:
		return address_base_r(0);

	case SIO_IR:
		return m_sio_ir;
	case SIO_IES:
	case SIO_IEC:
		return m_sio_ie;
	case SIO_CR:
		return m_reg[SIO_CR] | SIO_CR_ARB_DIAG_IDLE;

	case MCR:
		return m_nic ? m_nic->read() : 3;

	case GPCR_S:
	case GPCR_C:
		return m_gpcr;
	case GPDR:
		{
			u32 data = 0;
			for (unsigned i = 0; i < 9; i++)
				data |= reg_r(GPPR0 + i) << i;
			return data;
		}

	case KM_CSR:
		{
			u32 data = m_reg[KM_CSR];

			for (unsigned i = 0; i < 2; i++)
			{
				ps2_port const &port = m_port[i];

				if (port.state >= PS2_TX_REQUEST)
					data |= KM_CSR_K_WRT_PEND << i;
				if (port.state == PS2_IDLE)
					data |= KM_CSR_K_SM_IDLE << i;
				if (m_ps2[i]->data_signal())
					data |= KM_CSR_K_DATA << (i * 4);
				if (m_ps2[i]->clock_signal())
					data |= KM_CSR_K_CLK << (i * 4);
			}
			return data;
		}
	case K_RD:
	case M_RD:
		{
			ps2_port &port = m_port[offset - K_RD];
			u32 const data = port.rx;

			if (!machine().side_effects_disabled())
			{
				port.rx = 0;
				port.rx_count = 0;
			}
			return data;
		}

	case SSCR_A:
	case SSCR_B:
		return m_reg[offset] | ((m_reg[offset] & SSCR_DMA_PAUSE) ? SSCR_PAUSE_STATE : 0);
	case SHADOW_A:
	case SHADOW_B:
		{
			ns16550_device &uart = *m_uart[offset == SHADOW_B];
			if (machine().side_effects_disabled())
				return 0;
			u32 const lsr = uart.ins8250_r(5);
			u32 const msr = uart.ins8250_r(6);
			u32 const mcr = uart.ins8250_r(4);
			return lsr | (msr << 16) | (mcr << 24);
		}

	case EMCR:
		return m_reg[EMCR] | EMCR_ARB_IDLE;
	case ETCDC:
		return 0;
	case ETCIR:
		return m_reg[ETCIR] | (m_tx_busy ? 0 : ETCIR_IDLE);

	default:
		if (offset >= GPPR0 && offset <= GPPR8)
		{
			unsigned const pin = offset - GPPR0;

			if (pin < 8 && BIT(m_gpcr, pin))
				return BIT(m_gpdr, pin);
			else
				return m_gpio_in_cb[pin]();
		}

		return m_reg[offset];
	}
}

void sgi_ioc3_device::reg_w(offs_t offset, u32 data, u32 mem_mask)
{
	LOGMASKED(LOG_REG, "reg_w 0x%03x data 0x%08x (%s)\n", offset << 2, data, machine().describe_context());

	switch (offset)
	{
	case PCI_ID:
	case PCI_REV:
		break;
	case PCI_SCR:
		if (ACCESSING_BITS_0_15)
			command_w(0, data, mem_mask);
		break;
	case PCI_ADDR:
		address_base_w(0, data, mem_mask);
		break;

	case SIO_IR:
		// passthrough interrupts are cleared at the source
		m_sio_ir &= ~(data & ~u32(SIO_IR_SA_INT | SIO_IR_SB_INT));
		update_sio_int();
		break;
	case SIO_IES:
		m_sio_ie |= data;
		update_sio_int();
		break;
	case SIO_IEC:
		m_sio_ie &= ~data;
		update_sio_int();
		break;
	case SIO_CR:
		if (BIT(data, 0))
		{
			m_uart[0]->reset();
			m_uart[1]->reset();
		}
		m_reg[SIO_CR] = data & 0x0007'ffff;
		break;

	case MCR:
		if (m_nic)
			m_nic->write(data);
		break;

	case GPCR_S:
		m_gpcr |= data;
		update_gpio();
		break;
	case GPCR_C:
		m_gpcr &= ~data;
		update_gpio();
		break;
	case GPDR:
		m_gpdr = data & 0x1ff;
		update_gpio();
		break;

	case KM_CSR:
		m_reg[KM_CSR] = data & KM_CSR_WM;
		ps2_lines(0);
		ps2_lines(1);
		break;
	case K_RD:
	case M_RD:
		break;
	case K_WD:
	case M_WD:
		ps2_write(offset - K_WD, data);
		break;

	case SSCR_A:
	case SSCR_B:
		if (data & SSCR_RESET)
			serial_reset(offset == SSCR_B);
		m_reg[offset] = data & ~SSCR_PAUSE_STATE;
		if (!(data & SSCR_DMA_EN))
			m_reg[offset] &= ~SSCR_RX_DRAIN;
		if ((m_reg[SSCR_A] | m_reg[SSCR_B]) & SSCR_DMA_EN)
			m_serial_timer->adjust(attotime::from_usec(50), 0, attotime::from_usec(50));
		else
			m_serial_timer->enable(false);
		update_sio_int();
		break;
	case SRCIR_A:
	case SRCIR_A + SERIAL_REGS:
		// updating the pointer does not disarm the timer
		if (data & SRCIR_ARM)
			m_rx_armed[offset != SRCIR_A] = true;
		m_reg[offset] = data & 0xff8;
		update_sio_int();
		break;
	case STPIR_A:
	case STPIR_A + SERIAL_REGS:
		m_reg[offset] = data & 0xff8;
		update_sio_int();
		break;
	case SHADOW_A:
	case SHADOW_B:
		break;

	case EMCR:
		if (data & EMCR_RST)
			enet_reset();
		m_reg[EMCR] = data & ~EMCR_ARB_IDLE;
		set_loopback(data & EMCR_LOOPBACK);
		enet_transmit();
		break;
	case EISR:
		m_reg[EISR] &= ~data;
		enet_int();
		break;
	case EIER:
		m_reg[EIER] = data;
		enet_int();
		break;
	case ETCIR:
		m_reg[ETCIR] = data & 0xff80;
		break;
	case ETPIR:
		m_reg[ETPIR] = data & 0xff80;
		enet_transmit();
		break;
	case EMAR_H:
	case EMAR_L:
		{
			m_reg[offset] = data;

			// least significant byte first
			u8 const mac[] =
			{
				u8(m_reg[EMAR_L] >> 0), u8(m_reg[EMAR_L] >> 8), u8(m_reg[EMAR_L] >> 16), u8(m_reg[EMAR_L] >> 24),
				u8(m_reg[EMAR_H] >> 0), u8(m_reg[EMAR_H] >> 8)
			};
			set_mac(mac);
		}
		break;
	case ERCIR:
		m_reg[ERCIR] = data & 0xff8;
		break;
	case ERPIR:
		m_reg[ERPIR] = data & (ERPIR_ARM | 0xff8);
		m_rx_count = 0;
		enet_receive();
		break;
	case MICR:
		m_reg[MICR] = data & 0x7ff;
		if (BIT(data, 10))
			m_reg[MIDR_R] = phy_r(BIT(data, 5, 5), BIT(data, 0, 5));
		else
			phy_w(BIT(data, 5, 5), BIT(data, 0, 5), m_reg[MIDR_W]);
		break;
	case MIDR_R:
		break;

	default:
		if (offset >= GPPR0 && offset <= GPPR8)
		{
			unsigned const pin = offset - GPPR0;

			m_gpdr = (m_gpdr & ~(1U << pin)) | (BIT(data, 0) << pin);
			update_gpio();
		}
		else
			COMBINE_DATA(&m_reg[offset]);
		break;
	}
}

u32 sgi_ioc3_device::ssram_r(offs_t offset)
{
	// 16 data bits and parity per word
	return m_ssram[offset & ((m_reg[EMCR] & EMCR_BUFSIZ) ? 0xffff : 0x7fff)];
}

void sgi_ioc3_device::ssram_w(offs_t offset, u32 data, u32 mem_mask)
{
	COMBINE_DATA(&m_ssram[offset & ((m_reg[EMCR] & EMCR_BUFSIZ) ? 0xffff : 0x7fff)]);
	m_ssram[offset & ((m_reg[EMCR] & EMCR_BUFSIZ) ? 0xffff : 0x7fff)] &= 0x1ffff;
}

u8 sgi_ioc3_device::sio_r(offs_t offset)
{
	return m_sio_reg[offset];
}

void sgi_ioc3_device::sio_w(offs_t offset, u8 data)
{
	LOGMASKED(LOG_SIO, "sio_w 0x%03x data 0x%02x (%s)\n", offset, data, machine().describe_context());
	m_sio_reg[offset] = data;
}

template <unsigned Port> u8 sgi_ioc3_device::uart_r(offs_t offset)
{
	return m_uart[Port]->ins8250_r(offset ^ 3);
}

template <unsigned Port> void sgi_ioc3_device::uart_w(offs_t offset, u8 data)
{
	offset ^= 3;

	// the scratch register sets the clock prescaler when the divisor latch is enabled
	if (offset == 7 && data && BIT(m_uart[Port]->ins8250_r(3), 7))
	{
		LOGMASKED(LOG_SIO, "uart %c prescaler %d (%s)\n", 'a' + Port, data, machine().describe_context());
		m_uart[Port]->set_unscaled_clock(clock() * 2 / 3 / data);
	}
	else
		m_uart[Port]->ins8250_w(offset, data);
}

template <unsigned Select> u8 sgi_ioc3_device::bytebus_r(offs_t offset)
{
	return m_bytebus_in_cb[Select](offset ^ 3);
}

template <unsigned Select> void sgi_ioc3_device::bytebus_w(offs_t offset, u8 data)
{
	m_bytebus_out_cb[Select](offset ^ 3, data);
}

template <unsigned Port> void sgi_ioc3_device::uart_int_w(int state)
{
	u32 const mask = Port ? SIO_IR_SB_INT : SIO_IR_SA_INT;

	if (state)
		m_sio_ir |= mask;
	else
		m_sio_ir &= ~mask;

	update_sio_int();
}

void sgi_ioc3_device::update_sio_int()
{
	// transmit ring empty and receive ring threshold interrupts follow the state of the rings
	u32 const mask = serial_ring_mask();
	for (unsigned port = 0; port < 2; port++)
	{
		unsigned const base = port * SERIAL_REGS;
		u32 const count = ((m_reg[SRPIR_A + base] - m_reg[SRCIR_A + base]) & mask) >> 3;
		u32 const threshold = m_reg[SSCR_A + base] & SSCR_RX_THRESHOLD;

		m_sio_ir &= ~((SIO_IR_SA_TX_MT | SIO_IR_SA_RX_HIGH) << (port * SIO_IR_SHIFT));
		if (!((m_reg[STPIR_A + base] ^ m_reg[STCIR_A + base]) & mask))
			m_sio_ir |= SIO_IR_SA_TX_MT << (port * SIO_IR_SHIFT);
		if (count && count >= threshold)
			m_sio_ir |= SIO_IR_SA_RX_HIGH << (port * SIO_IR_SHIFT);
	}

	m_sio_int_cb(bool(m_sio_ir & m_sio_ie));
}

void sgi_ioc3_device::update_gpio()
{
	for (unsigned i = 0; i < 8; i++)
		if (BIT(m_gpcr, i))
			m_gpio_out_cb[i](BIT(m_gpdr, i));
}

/*
 * Serial DMA uses rings with eight byte entries, containing a status or
 * control byte for each of four characters followed by the characters.
 */
void sgi_ioc3_device::serial_reset(unsigned port)
{
	unsigned const base = port * SERIAL_REGS;

	m_reg[STPIR_A + base] = 0;
	m_reg[STCIR_A + base] = 0;
	m_reg[SRPIR_A + base] = 0;
	m_reg[SRCIR_A + base] = 0;
	m_rx_armed[port] = false;
}

u64 sgi_ioc3_device::serial_ring(unsigned port, bool rx) const
{
	u64 const base = (u64(m_reg[SBBR_H]) << 32) | (m_reg[SBBR_L] & 0xffff'f000);

	return base + (port * 2 + (rx ? 1 : 0)) * (serial_ring_mask() + 8);
}

TIMER_CALLBACK_MEMBER(sgi_ioc3_device::serial_dma)
{
	u32 const mask = serial_ring_mask();

	for (unsigned port = 0; port < 2; port++)
	{
		unsigned const base = port * SERIAL_REGS;
		u32 const sscr = m_reg[SSCR_A + base];

		if (!(sscr & SSCR_DMA_EN) || (sscr & SSCR_DMA_PAUSE))
		{
			m_reg[SSCR_A + base] &= ~SSCR_RX_DRAIN;
			continue;
		}

		ns16550_device &uart = *m_uart[port];
		u32 ir = 0;

		// transmit
		u32 stcir = m_reg[STCIR_A + base] & mask;
		if (stcir != (m_reg[STPIR_A + base] & mask) && BIT(uart.ins8250_r(5), 5))
		{
			u64 const entry = serial_ring(port, false) + stcir;
			u32 const control = m_bridge->dma_r(m_slot, entry + 4);
			u32 const data = m_bridge->dma_r(m_slot, entry + 0);

			for (unsigned i = 0; i < 4; i++)
			{
				u8 const cb = control >> (24 - i * 8);
				u8 const ch = data >> (24 - i * 8);

				switch (cb & 0xc0)
				{
				case 0x40: uart.ins8250_w(0, ch); break;
				case 0x80: uart.ins8250_w(4, ch); break;
				}
				if (BIT(cb, 5))
					ir |= SIO_IR_SA_TX_EXPL;
			}

			stcir = (stcir + 8) & mask;
			m_reg[STCIR_A + base] = stcir;
		}

		// receive
		u32 srpir = m_reg[SRPIR_A + base] & mask;
		u32 const srcir = m_reg[SRCIR_A + base] & mask;
		bool received = false;
		while (BIT(uart.ins8250_r(5), 0) && (((srpir + 8) & mask) != srcir))
		{
			u32 status = 0;
			u32 data = 0;
			for (unsigned i = 0; i < 4 && BIT(uart.ins8250_r(5), 0); i++)
			{
				data |= u32(uart.ins8250_r(0)) << (24 - i * 8);
				status |= 0x80U << (24 - i * 8);
			}

			u64 const entry = serial_ring(port, true) + srpir;
			m_bridge->dma_w(m_slot, entry + 0, data);
			m_bridge->dma_w(m_slot, entry + 4, status);
			srpir = (srpir + 8) & mask;
			received = true;
		}
		// received characters are never held back, so nothing remains to be drained
		m_reg[SSCR_A + base] &= ~SSCR_RX_DRAIN;

		if (received)
		{
			m_reg[SRPIR_A + base] = srpir;
			if (m_rx_armed[port])
			{
				m_rx_armed[port] = false;
				ir |= SIO_IR_SA_RX_TIMER;
			}
		}

		m_sio_ir |= ir << (port * SIO_IR_SHIFT);
	}

	update_sio_int();
}

// host side of the PS/2 protocol
void sgi_ioc3_device::ps2_lines(unsigned port)
{
	ps2_port const &p = m_port[port];
	u32 const control = m_reg[KM_CSR] >> (port * 4);

	if (p.state != PS2_IDLE)
		return;

	m_ps2[port]->data_write_from_mb((control & KM_CSR_K_PULL_DATA) ? 0 : 1);
	m_ps2[port]->clock_write_from_mb((control & KM_CSR_K_PULL_CLK) ? 0 : 1);
}

void sgi_ioc3_device::ps2_write(unsigned port, u8 data)
{
	LOGMASKED(LOG_PS2, "ps2_write %d data 0x%02x (%s)\n", port, data, machine().describe_context());

	ps2_port &p = m_port[port];

	// data, odd parity and stop bits
	p.shift = data | (BIT(~std::popcount(u32(data)), 0) << 8) | 0x200;
	p.bits = 0;
	p.state = PS2_TX_REQUEST;

	// hold the clock low, then request to send
	m_ps2[port]->clock_write_from_mb(0);
	p.timer->adjust(attotime::from_usec(100), port);
}

TIMER_CALLBACK_MEMBER(sgi_ioc3_device::ps2_timer)
{
	ps2_port &p = m_port[param];

	if (p.state == PS2_TX_REQUEST)
	{
		p.state = PS2_TX;

		m_ps2[param]->data_write_from_mb(0);
		m_ps2[param]->clock_write_from_mb(1);

		// give up if there is no response
		p.timer->adjust(attotime::from_msec(20), param);
	}
	else
	{
		LOGMASKED(LOG_PS2, "ps2 port %d timeout state %d\n", param, p.state);

		p.state = PS2_IDLE;
		p.bits = 0;
		ps2_lines(param);
	}
}

template <unsigned Port> void sgi_ioc3_device::ps2_data_w(int state)
{
	m_port[Port].data = state;
}

template <unsigned Port> void sgi_ioc3_device::ps2_clock_w(int state)
{
	ps2_port &p = m_port[Port];

	if (state == p.clock)
		return;
	p.clock = state;

	// act on falling edges only
	if (state)
		return;

	switch (p.state)
	{
	case PS2_IDLE:
		// start bit, unless the clock is being inhibited
		if (!p.data && !(m_reg[KM_CSR] & (KM_CSR_K_PULL_CLK << (Port * 4))))
		{
			p.state = PS2_RX;
			p.bits = 0;
			p.shift = 0;
			p.timer->adjust(attotime::from_msec(20), Port);
		}
		break;

	case PS2_RX:
		p.shift |= p.data << p.bits;
		if (++p.bits == 10)
		{
			u8 const data = u8(p.shift);
			bool const error = !BIT(std::popcount(u32(p.shift & 0x1ff)), 0) || !BIT(p.shift, 9);

			p.timer->enable(false);
			p.state = PS2_IDLE;
			p.bits = 0;
			ps2_receive(Port, data, error);
		}
		break;

	case PS2_TX:
		if (p.bits < 10)
			m_ps2[Port]->data_write_from_mb(BIT(p.shift, p.bits++));
		else
		{
			// acknowledge
			p.timer->enable(false);
			p.state = PS2_IDLE;
			p.bits = 0;
			ps2_lines(Port);
		}
		break;

	default:
		break;
	}
}

void sgi_ioc3_device::ps2_receive(unsigned port, u8 data, bool error)
{
	LOGMASKED(LOG_PS2, "ps2_receive %d data 0x%02x%s\n", port, data, error ? " error" : "");

	ps2_port &p = m_port[port];

	if (p.rx_count < 3)
	{
		p.rx |= u32(data) << (16 - p.rx_count * 8);
		p.rx |= KM_RD_VALID_0 >> p.rx_count;
		if (error)
			p.rx |= 0x0400'0000 >> p.rx_count;
		if (port)
			p.rx |= 0x0800'0000;
		p.rx_count++;
	}
	else
		p.rx |= KM_RD_OFLO;

	m_sio_ir |= SIO_IR_KBD_INT;
	update_sio_int();
}

u16 sgi_ioc3_device::phy_r(unsigned phy, unsigned reg)
{
	if (phy != PHY_ADDRESS)
		return 0xffff;

	switch (reg)
	{
	case 0: return m_phy_bmcr;
	case 1: return 0x782d; // link up, negotiation complete
	case 2: return 0x2000; // National Semiconductor
	case 3: return 0x5c01; // DP83840A
	case 4: return m_phy_anar;
	case 5: return 0x45e1; // link partner supports everything
	case 6: return 0x0001;
	default: return 0;
	}
}

void sgi_ioc3_device::phy_w(unsigned phy, unsigned reg, u16 data)
{
	if (phy != PHY_ADDRESS)
		return;

	switch (reg)
	{
	case 0: m_phy_bmcr = data & 0x7dff; break; // reset and restart are self-clearing
	case 4: m_phy_anar = data; break;
	}
}

void sgi_ioc3_device::enet_reset()
{
	cancel_send();
	cancel_receive();

	// ring base and station address registers are not affected
	for (unsigned const reg : { EMCR, EISR, EIER, ERCSR, ERBAR, ERCIR, ERPIR, ERTR, ETCSR, ERSR, ETCDC, EBIR, ETCIR, ETPIR })
		m_reg[reg] = 0;
	m_tx_busy = false;
	m_tx_intr = false;
	m_rx_queue.clear();
	m_rx_size = 0;
	m_rx_count = 0;
	set_loopback(false);
}

void sgi_ioc3_device::enet_int()
{
	m_enet_int_cb(bool(m_reg[EISR] & m_reg[EIER]));
}

void sgi_ioc3_device::enet_transmit()
{
	if (m_tx_busy || (m_reg[EMCR] & (EMCR_TXDMAEN | EMCR_TXEN)) != (EMCR_TXDMAEN | EMCR_TXEN))
		return;

	u32 const mask = BIT(m_reg[ETBR_L], 0) ? 0xff80 : 0x3f80;

	if ((m_reg[ETCIR] & mask) == (m_reg[ETPIR] & mask))
		return;

	u64 const desc = ((u64(m_reg[ETBR_H]) << 32) | (m_reg[ETBR_L] & 0xffff'c000)) + (m_reg[ETCIR] & mask);
	u32 const cmd = m_bridge->dma_r(m_slot, desc + 0);
	u32 const cnt = m_bridge->dma_r(m_slot, desc + 4);

	unsigned length = 0;
	auto const append = [this, &length] (u64 address, unsigned count)
	{
		for (; count && length < TX_BUF_SIZE - 64; count--, address++)
			m_tx_buf[length++] = m_bridge->dma_r(m_slot, address & ~u64(3)) >> (24 - (address & 3) * 8);
	};
	auto const pointer = [this] (u64 address)
	{
		return (u64(m_bridge->dma_r(m_slot, address)) << 32) | m_bridge->dma_r(m_slot, address + 4);
	};

	if (cmd & ETXD_D0V)
		append(desc + 24, cnt & 0x7f);
	if (cmd & ETXD_B1V)
		append(pointer(desc + 8), BIT(cnt, 8, 11));
	if (cmd & ETXD_B2V)
		append(pointer(desc + 16), BIT(cnt, 20, 11));

	LOGMASKED(LOG_ENET, "transmit cmd 0x%08x cnt 0x%08x length %d\n", cmd, cnt, length);

	if (m_reg[EMCR] & EMCR_PADEN)
		while (length < 60)
			m_tx_buf[length++] = 0;

	// no frame check sequence in loopback mode
	bool const loopback = m_reg[EMCR] & EMCR_LOOPBACK;
	if (!loopback)
	{
		u32 const fcs = util::crc32_creator::simple(m_tx_buf.get(), length);
		for (unsigned i = 0; i < 4; i++)
			m_tx_buf[length++] = fcs >> (i * 8);
	}

	m_tx_busy = true;
	m_tx_intr = cmd & ETXD_INTWHENDONE;

	send(m_tx_buf.get(), length, loopback ? 0 : 4);
}

void sgi_ioc3_device::send_complete_cb(int result)
{
	u32 const mask = BIT(m_reg[ETBR_L], 0) ? 0xff80 : 0x3f80;

	m_tx_busy = false;
	m_reg[ETCIR] = (m_reg[ETCIR] + 0x80) & mask;

	if (m_tx_intr)
		m_reg[EISR] |= EISR_TXEXPLICIT;
	if (m_reg[ETCIR] == (m_reg[ETPIR] & mask))
		m_reg[EISR] |= EISR_TXEMPTY;
	enet_int();

	enet_transmit();
}

int sgi_ioc3_device::recv_start_cb(u8 *buf, int length)
{
	if ((m_reg[EMCR] & (EMCR_RXDMAEN | EMCR_RXEN)) != (EMCR_RXDMAEN | EMCR_RXEN))
		return -1;

	// packets wait in the external memory until there are receive buffers
	unsigned const limit = (m_reg[EMCR] & EMCR_BUFSIZ) ? 0x20000 : 0x10000;
	if (m_rx_size + length > limit)
	{
		m_reg[EISR] |= EISR_RXOFLO;
		enet_int();
		return -1;
	}

	m_rx_size += length;
	m_rx_queue.emplace_back(buf, buf + length);

	return length;
}

void sgi_ioc3_device::recv_complete_cb(int result)
{
	enet_receive();
}

void sgi_ioc3_device::enet_receive()
{
	if (!(m_reg[EMCR] & EMCR_RXDMAEN))
		return;

	bool received = false;
	while (!m_rx_queue.empty() && (m_reg[ERCIR] & 0xff8) != (m_reg[ERPIR] & 0xff8))
	{
		std::vector<u8> const packet(std::move(m_rx_queue.front()));
		m_rx_queue.pop_front();
		m_rx_size -= packet.size();

		u32 const consumer = m_reg[ERCIR] & 0xff8;
		u64 const ring = ((u64(m_reg[ERBR_H]) << 32) | (m_reg[ERBR_L] & 0xffff'f000)) + consumer;
		u64 const buffer = (u64(m_bridge->dma_r(m_slot, ring)) << 32) | m_bridge->dma_r(m_slot, ring + 4);

		LOGMASKED(LOG_ENET, "receive length %d consumer 0x%03x buffer 0x%016x\n", packet.size(), consumer, buffer);

		// ones complement sum of the data
		u32 sum = 0;
		for (unsigned i = 0; i < packet.size(); i++)
			sum += BIT(i, 0) ? packet[i] : (packet[i] << 8);
		while (sum >> 16)
			sum = (sum & 0xffff) + (sum >> 16);

		u64 address = buffer + BIT(m_reg[EMCR], 3, 6) * 2;
		for (u8 const data : packet)
		{
			unsigned const shift = 24 - (address & 3) * 8;
			m_bridge->dma_w(m_slot, address & ~u64(3), u32(data) << shift, 0xffU << shift);
			address++;
		}

		u32 status = (m_reg[EMCR] & EMCR_LOOPBACK) ? 0 : ERXBUF_GOODPKT;
		if (BIT(packet[0], 0))
			status |= std::all_of(&packet[0], &packet[6], [] (u8 data) { return data == 0xff; }) ? 0x0800'0000 : 0x0400'0000;

		m_bridge->dma_w(m_slot, buffer + 4, status);
		m_bridge->dma_w(m_slot, buffer + 0, ERXBUF_V | (packet.size() << 16) | sum);

		m_reg[ERCIR] = (consumer + 8) & 0xff8;
		m_rx_count++;
		received = true;
	}

	if (received)
	{
		if (m_reg[ERPIR] & ERPIR_ARM)
		{
			m_reg[ERPIR] &= ~ERPIR_ARM;
			m_reg[EISR] |= EISR_RXTIMERINT;
		}
		if (m_rx_count >= (m_reg[ERCSR] & 0x1ff))
			m_reg[EISR] |= EISR_RXTHRESHINT;
		enet_int();
	}
}
