#pragma once

#include "WatchersManager.h"
#include "utils/Platform.h"

class BatteryLevelWatcher : public IWatcher
{
public:
	static BatteryLevelWatcher& getInstance();
	void update(bool force = false);

	Utils::Platform::BatteryInformation& getBatteryInfo() { return mBatteryInfo; }

protected:
	// Updated on the UI thread before rendering.
	bool enabled() override { return false; }
	int updateTime() override { return 5000; }

	bool check() override;

private:
	BatteryLevelWatcher() = default;
	std::chrono::steady_clock::time_point mNextCheck{};
	Utils::Platform::BatteryInformation mBatteryInfo;	
};
