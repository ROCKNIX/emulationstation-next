#include "BatteryLevelWatcher.h"

#if defined(__linux__)
#include <time.h>
#endif

#if defined(__linux__) && defined(HAVE_UDEV)
#include <libudev.h>
#include <memory>
#include <string_view>
#endif

namespace
{
bool resumedFromSuspend()
{
#if defined(__linux__) && defined(CLOCK_BOOTTIME)
	timespec monotonic, boot;
	if (clock_gettime(CLOCK_MONOTONIC, &monotonic) != 0 ||
	    clock_gettime(CLOCK_BOOTTIME, &boot) != 0)
		return false;

	using namespace std::chrono;
	const auto suspendTime = seconds(boot.tv_sec - monotonic.tv_sec) +
		nanoseconds(boot.tv_nsec - monotonic.tv_nsec);
	static auto previousSuspendTime = suspendTime;
	const bool resumed = suspendTime - previousSuspendTime > milliseconds(1);
	previousSuspendTime = suspendTime;
	return resumed;
#else
	return false;
#endif
}

bool powerSupplyChanged()
{
#if defined(__linux__) && defined(HAVE_UDEV)
	const auto openMonitor = []() -> udev_monitor* {
		auto context = std::unique_ptr<udev, decltype(&udev_unref)>(udev_new(), udev_unref);
		if (!context)
			return nullptr;

		auto monitor = udev_monitor_new_from_netlink(context.get(), "udev");
		if (monitor &&
		    (udev_monitor_filter_add_match_subsystem_devtype(monitor, "power_supply", nullptr) < 0 ||
		     udev_monitor_enable_receiving(monitor) < 0))
		{
			udev_monitor_unref(monitor);
			return nullptr;
		}
		return monitor;
	};

	static auto monitor = std::unique_ptr<udev_monitor, decltype(&udev_monitor_unref)>(
		openMonitor(), udev_monitor_unref);
	bool changed = false;
	if (monitor)
	{
		while (auto device = udev_monitor_receive_device(monitor.get()))
		{
			const char* name = udev_device_get_sysname(device);
			if (name && std::string_view(name).find("ps-controller-battery-") != 0)
				changed = true;
			udev_device_unref(device);
		}
	}
	return changed;
#else
	return false;
#endif
}
}

BatteryLevelWatcher& BatteryLevelWatcher::getInstance()
{
	static BatteryLevelWatcher watcher;
	return watcher;
}

void BatteryLevelWatcher::update(bool force)
{
	const bool resumed = resumedFromSuspend();
	const bool powerChanged = powerSupplyChanged();
	const bool refresh = force || resumed || powerChanged;
	const auto now = std::chrono::steady_clock::now();
	if (refresh || now >= mNextCheck)
	{
		WatchersManager::CheckComponent(this);
		// An RK817 power event can arrive before the driver finishes reading the gauge.
		mNextCheck = now + std::chrono::milliseconds(refresh ? 250 : updateTime());
	}
}

bool BatteryLevelWatcher::check()
{
	auto batteryInfo = Utils::Platform::queryBatteryInformation();
	bool changed = batteryInfo.hasBattery != mBatteryInfo.hasBattery || batteryInfo.isCharging != mBatteryInfo.isCharging || batteryInfo.level != mBatteryInfo.level;
	mBatteryInfo = batteryInfo;
	return changed;
}
