#pragma once
// Headless probes supply their own grid and do not load the editor data model.
#ifndef CHAMBER_LIFETIME_FIXTURE
CVoxelTestChamber::CVoxelTestChamber() = default;
void CVoxelTestChamber::BroadcastModifiedStatusChanged() {}
#endif
CVoxelTestChamber::~CVoxelTestChamber() = default;
CVoxelTestChamber g_TestChamber;
