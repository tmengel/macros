// Rho UE calibration, after step "ue": the payload of TowerRhoToBackground::set_eta_calib_path
// (CDBHistos: w, alpha, beta per layer, eta strip, vertex z and Q') from the merged
// RhoUECalibMaker output.
//   hadd ue_all.root ue_*.root
//   root -l -b -q 'make_rho_ue_payload.C("ue_all.root", "rho_ue_payload.root", 50, 1)'
// min_events: (strip, z, Q') bins with fewer events take the nearest fitted Q' bin at the same
// z, then the nearest z. rho_passes: 1 for step "ue", 2 for step "ue2" (recorded in the payload, 0 = not).
// The root process exits with the return code of the builder (as the other make_*.C).

#include <rhouecalib/RhoUECalibPayload.h>

#include <TSystem.h>

R__LOAD_LIBRARY(librhouecalib.so)

void make_rho_ue_payload(const std::string &sums = "ue_all.root", const std::string &payload = "rho_ue_payload.root",
                         const double min_events = 50, const int rho_passes = 0)
{
  gSystem->Exit(RhoUECalibPayload::MakeRhoUEPayload(sums, payload, min_events, rho_passes));
}
