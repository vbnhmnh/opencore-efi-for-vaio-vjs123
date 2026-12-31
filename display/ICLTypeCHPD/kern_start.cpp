//
//  ICLTypeCHPD - Lilu plugin
//
//  Ice Lake laptops without Thunderbolt report a USB-C display through the PCH
//  ("legacy") hot plug pins. Apple's AppleIntelICLLPGraphicsFramebuffer gets that
//  interrupt, but then only reads the Thunderbolt / DP Alt Mode live state
//  (0x1638A0) and decides that nothing is connected. This plugin also checks the
//  legacy live state (SDEISR, 0xC4000, bit 24 + n for Type-C port n).
//
//  Such a port is hard-wired, so the lane assignment register is empty too. The
//  driver then releases the port. Report all four lanes, as Linux does.
//
//  When the display is turned off, disableMgPhyClocks refuses this port mode and
//  leaves the port's PLL running, although its caller expects both modes to work.
//  Run it as DP Alt Mode, so the PLL is off before the port loses power for sleep.
//
//  With an external display the driver can also ask for the DC6 power state while
//  it is already on, and panics ("DC6 is already enabled"). Ignore that request:
//  DC6 stays on, and the next disableHWDC6 turns it off as usual. The most recent
//  callers are kept in the "DC6Extra<n>" properties of this service.
//

#include <Headers/kern_api.hpp>
#include <Headers/kern_util.hpp>
#include <Headers/plugin_start.hpp>

static const char *pathICL[] {
	"/System/Library/Extensions/AppleIntelICLLPGraphicsFramebuffer.kext/Contents/MacOS/AppleIntelICLLPGraphicsFramebuffer"
};

static KernelPatcher::KextInfo kextICL {
	"com.apple.driver.AppleIntelICLLPGraphicsFramebuffer", pathICL, 1, {}, {}, KernelPatcher::KextInfo::Unloaded
};

static constexpr uint32_t RegSDEISR      = 0xC4000;
static constexpr uint32_t FirstTypeCDDI  = 2;
static constexpr uint32_t LastTypeCDDI   = 5;
static constexpr uint32_t LegacyBitBase  = 24;
static constexpr uint32_t PortModeLegacy = 4;      // value the driver itself uses for this interrupt
static constexpr uint32_t PortModeAlt    = 3;      // DP Alt Mode
static constexpr size_t   PllRegOffset   = 0x668;  // AppleIntelPort -> address of the port's PLL enable register
static constexpr size_t   DC6AllowedOffset = 0xB38; // controller -> 1 when DC6 is in use
static constexpr size_t   DC6CountOffset   = 0xBF4; // controller -> DC6 request count, 1 = on
static constexpr uint32_t AllLanes       = 0xF;
static constexpr size_t   PortModeOffset = 0x448;   // AppleIntelPort -> current port mode
static constexpr size_t   PortConfigOffset = 0x440; // AppleIntelPort -> PortConfig*, first field is the DDI

using t_probe  = uint32_t (*)(void *port);
using t_read32 = uint32_t (*)(void *port, uint32_t reg);

static mach_vm_address_t orgProbeHPDState;
static mach_vm_address_t orgProbePortMode;
static mach_vm_address_t orgGetLaneMask;
static mach_vm_address_t orgDisableClocks;
static mach_vm_address_t orgEnableDC6;
static mach_vm_address_t orgDisableDC6;
static mach_vm_address_t driverBase;
static t_read32 readRegister32;
static uint32_t lastState[LastTypeCDDI + 1];

static bool isLegacyConnected(void *port) {
	auto config = getMember<uint32_t *>(port, PortConfigOffset);
	if (!config)
		return false;

	uint32_t ddi = config[0];
	if (ddi < FirstTypeCDDI || ddi > LastTypeCDDI)
		return false;

	uint32_t isr = readRegister32(port, RegSDEISR);
	bool connected = isr != 0xFFFFFFFF && (isr & (1U << (LegacyBitBase + ddi - FirstTypeCDDI))) != 0;

	// Log changes only: 1 = not connected, 2 = connected
	uint32_t state = connected ? 2 : 1;
	if (lastState[ddi] != state) {
		lastState[ddi] = state;
		SYSLOG("iclhpd", "ddi %u SDEISR 0x%08X legacy connected %d", ddi, isr, connected);
	}
	return connected;
}

static uint32_t wrapProbeHPDState(void *port) {
	uint32_t state = FunctionCast(wrapProbeHPDState, orgProbeHPDState)(port);
	if (state == 0 && isLegacyConnected(port))
		return 1;
	return state;
}

static uint32_t wrapProbePortMode(void *port) {
	uint32_t mode = FunctionCast(wrapProbePortMode, orgProbePortMode)(port);
	if (mode == 0 && isLegacyConnected(port))
		return PortModeLegacy;
	return mode;
}

static uint32_t wrapGetLaneMask(void *port) {
	uint32_t mask = FunctionCast(wrapGetLaneMask, orgGetLaneMask)(port);
	uint32_t mode = getMember<uint32_t>(port, PortModeOffset);

	static uint32_t lastMask = 0xFFFFFFFF, lastMode = 0xFFFFFFFF;
	if (mask != lastMask || mode != lastMode) {
		lastMask = mask;
		lastMode = mode;
		SYSLOG("iclhpd", "lane mask 0x%X in port mode %u", mask, mode);
	}

	if (mask == 0 && mode == PortModeLegacy)
		return AllLanes;
	return mask;
}

static void wrapDisableClocks(void *port) {
	auto &mode = getMember<uint32_t>(port, PortModeOffset);
	if (mode != PortModeLegacy) {
		FunctionCast(wrapDisableClocks, orgDisableClocks)(port);
		return;
	}

	uint32_t pllReg = getMember<uint32_t>(port, PllRegOffset);
	uint32_t before = readRegister32(port, pllReg);
	mode = PortModeAlt;
	FunctionCast(wrapDisableClocks, orgDisableClocks)(port);
	mode = PortModeLegacy;
	SYSLOG("iclhpd", "PLL 0x%X off: 0x%08X -> 0x%08X", pllReg, before, readRegister32(port, pllReg));
}

struct DC6Event {
	uint32_t caller;  // offset in the driver
	int16_t count;    // request count before the call
	char kind;        // E = enable, D = disable, X = ignored enable
};

static constexpr uint32_t DC6EventNum = 40;
static DC6Event dc6Events[DC6EventNum];
static volatile SInt32 dc6EventIndex;
static volatile SInt32 dc6Extra;

static void recordDC6(char kind, int32_t count, void *caller) {
	auto &e = dc6Events[static_cast<uint32_t>(OSIncrementAtomic(&dc6EventIndex)) % DC6EventNum];
	e.caller = static_cast<uint32_t>(reinterpret_cast<mach_vm_address_t>(caller) - driverBase);
	e.count = static_cast<int16_t>(count);
	e.kind = kind;
}

static void reportDC6() {
	SInt32 n = OSIncrementAtomic(&dc6Extra) + 1;
	SYSLOG("iclhpd", "ignored extra DC6 request %d", n);
	if (n > 8 || !ADDPR(selfInstance))
		return;

	static char text[DC6EventNum * 20];
	size_t pos = 0;
	uint32_t next = static_cast<uint32_t>(dc6EventIndex);
	for (uint32_t i = 0; i < DC6EventNum && pos + 20 < sizeof(text); i++) {
		auto &e = dc6Events[(next + i) % DC6EventNum];
		if (e.kind)
			pos += snprintf(text + pos, sizeof(text) - pos, "%c%x:%d ", e.kind, e.caller, e.count);
	}
	char key[16];
	snprintf(key, sizeof(key), "DC6Extra%d", n);
	ADDPR(selfInstance)->setProperty(key, text);
}

static void wrapEnableDC6(void *controller) {
	int32_t count = getMember<int32_t>(controller, DC6CountOffset);
	if (getMember<uint32_t>(controller, DC6AllowedOffset) == 1 && count > 0) {
		recordDC6('X', count, __builtin_return_address(0));
		reportDC6();
		return;
	}
	recordDC6('E', count, __builtin_return_address(0));
	FunctionCast(wrapEnableDC6, orgEnableDC6)(controller);
}

static void wrapDisableDC6(void *controller) {
	recordDC6('D', getMember<int32_t>(controller, DC6CountOffset), __builtin_return_address(0));
	FunctionCast(wrapDisableDC6, orgDisableDC6)(controller);
}

static void processKext(void *, KernelPatcher &patcher, size_t index, mach_vm_address_t address, size_t size) {
	if (kextICL.loadIndex != index)
		return;

	readRegister32 = patcher.solveSymbol<t_read32>(index, "__ZN14AppleIntelPort14readRegister32Ej", address, size);
	if (!readRegister32) {
		SYSLOG("iclhpd", "failed to find readRegister32, error %d", patcher.getError());
		patcher.clearError();
		return;
	}

	driverBase = address;

	KernelPatcher::RouteRequest requests[] {
		{"__ZN17AppleIntelPortHAL13probeHPDStateEv", wrapProbeHPDState, orgProbeHPDState},
		{"__ZN17AppleIntelPortHAL13probePortModeEv", wrapProbePortMode, orgProbePortMode},
		{"__ZN17AppleIntelPortHAL25getMgPhyLaneConfigBitMaskEv", wrapGetLaneMask, orgGetLaneMask},
		{"__ZN17AppleIntelPortHAL18disableMgPhyClocksEv", wrapDisableClocks, orgDisableClocks},
		{"__ZN31AppleIntelFramebufferController11enableHWDC6Ev", wrapEnableDC6, orgEnableDC6},
		{"__ZN31AppleIntelFramebufferController12disableHWDC6Ev", wrapDisableDC6, orgDisableDC6},
	};
	if (patcher.routeMultiple(index, requests, address, size)) {
		SYSLOG("iclhpd", "installed");
	} else {
		SYSLOG("iclhpd", "failed to install, error %d", patcher.getError());
		patcher.clearError();
	}
}

static const char *bootargOff[]   { "-iclhpdoff" };
static const char *bootargDebug[] { "-iclhpddbg" };
static const char *bootargBeta[]  { "-iclhpdbeta" };

PluginConfiguration ADDPR(config) {
	xStringify(PRODUCT_NAME),
	parseModuleVersion(xStringify(MODULE_VERSION)),
	LiluAPI::AllowNormal,
	bootargOff, arrsize(bootargOff),
	bootargDebug, arrsize(bootargDebug),
	bootargBeta, arrsize(bootargBeta),
	KernelVersion::BigSur,
	KernelVersion::Sonoma,
	[]() {
		lilu.onKextLoadForce(&kextICL, 1, processKext);
	}
};
