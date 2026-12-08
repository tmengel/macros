#ifndef FUN4ALL_RHOUECALIB_SIM_C
#define FUN4ALL_RHOUECALIB_SIM_C

// Rho UE calibration from minimum-bias HIJING DSTs (towers already calibrated; MbdOut and
// GlobalVertexMap in the DST), the same three steps and outputs as Fun4All_RhoUECalib.C.
// The input is one DST or a ".list" of DSTs. Minimum bias with the simulation centrality
// scales. No bunch-crossing or off-band veto (none in the simulation); the makers select
// Au+Au minimum bias with an MBD vertex inside the class range in z.
//
//   root -l -b -q 'Fun4All_RhoUECalib_Sim.C(0, "DST_UNSCALED_mb_hijing31_pass2-00000.root", "knee_31_0.root", "knee")'
//   root -l -b -q 'Fun4All_RhoUECalib_Sim.C(0, "<file or list>", "smap_31_0.root", "smap", "knee.txt")'
//   root -l -b -q 'Fun4All_RhoUECalib_Sim.C(0, "<file or list>", "ue_31_0.root", "ue", "knee.txt", "smap_payload.root")'

#include <GlobalVariables.C>

#include <calotrigger/MinimumBiasClassifier.h>

#include <ffamodules/CDBInterface.h>
#include <ffamodules/FlagHandler.h>

#include <fun4all/Fun4AllDstInputManager.h>
#include <fun4all/Fun4AllRunNodeInputManager.h>
#include <fun4all/Fun4AllServer.h>

#include <globalvertex/GlobalVertex.h>

#include <jetbackground/DetermineTowerRho.h>
#include <jetbackground/RetowerCEMC.h>
#include <jetbackground/TowerRho.h>

#include <jetbase/TowerJetInput.h>

#include <phool/recoConsts.h>

#include <rhouecalib/MbdChargeHistMaker.h>
#include <rhouecalib/RhoUECalibBase.h>
#include <rhouecalib/RhoUECalibMaker.h>
#include <rhouecalib/TowerShapeMapMaker.h>

#include <TSystem.h>

#include "RhoUECalibRho.C"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

R__LOAD_LIBRARY(libfun4all.so)
R__LOAD_LIBRARY(libffamodules.so)
R__LOAD_LIBRARY(libglobalvertex.so)
R__LOAD_LIBRARY(libcalotrigger.so)
R__LOAD_LIBRARY(libjetbase.so)
R__LOAD_LIBRARY(libjetbackground.so)
R__LOAD_LIBRARY(librhouecalib.so)

void Fun4All_RhoUECalib_Sim(
    const int nEvents = 0,
    // HIJING DST, or a ".list" of them
    const std::string &infile = "DST_UNSCALED_mb_hijing31_pass2-00000.root",
    const std::string &outfile = "rho_ue_calib_sim.root",
    // "knee", "smap" or "ue"
    const std::string &step = "knee",
    // knee table of make_knee_table.C ("smap" and "ue")
    const std::string &knee_table = "",
    // tower shape map payload of make_tower_shape_payload.C ("ue"; "" = rho without the s-map)
    const std::string &tower_shape_payload = "",
    // seed jet acceptance of the per-layer rho ("ue"): < 0 = the tower eta range shrunk by R,
    // else |eta_jet| < seed_abs_eta (5 = every jet)
    const float seed_abs_eta = -1,
    const std::string &cdbtag = "MDC2",
    const int run_number = 31,
    // simulation centrality scales of MinimumBiasClassifier: "" = CentralityScale / CentralityVertexScale
    // of the CDB tag; else a directory with scales/cdb_centrality_scale_1.root and
    // vertexscales/cdb_centrality_vertex_scale_1.root (MDC2 run 31 has no CDB scales; see the README)
    const std::string &centrality_dir = "",
    // tower node prefix: "TOWERINFO_CALIB", or e.g. "TOWERINFO_CALIB_HIJ" for the HIJING-only towers
    // of an embedding production (the payload must be made from the towers it will subtract)
    const std::string &tower_prefix = "TOWERINFO_CALIB",
    // run the MinimumBiasClassifier (needs MbdPmtContainer); false: use the MinimumBiasInfo of the DST
    const bool mb_classifier = true,
    // step "ue2": UE payload of the "ue" step, used in the first pass (see RhoUECalibRho.C)
    const std::string &pass1_ue_payload = "")
{
  if (step != "knee" && step != "smap" && step != "ue" && step != "ue2")
  {
    std::cout << "Fun4All_RhoUECalib_Sim: unknown step " << step << std::endl;
    gSystem->Exit(1);
  }
  if (step == "ue2" && pass1_ue_payload.empty())
  {
    std::cout << "Fun4All_RhoUECalib_Sim: step ue2 needs the UE payload of the ue step" << std::endl;
    gSystem->Exit(1);
  }
  if (step != "knee" && knee_table.empty())
  {
    std::cout << "Fun4All_RhoUECalib_Sim: step " << step << " needs the knee table" << std::endl;
    gSystem->Exit(1);
  }

  std::vector<std::string> files;
  if (infile.size() > 5 && infile.compare(infile.size() - 5, 5, ".list") == 0)
  {
    std::ifstream list(infile);
    std::string line;
    while (list >> line)
    {
      files.push_back(line);
    }
  }
  else
  {
    files.push_back(infile);
  }
  if (files.empty())
  {
    std::cout << "Fun4All_RhoUECalib_Sim: no input files in " << infile << std::endl;
    gSystem->Exit(1);
  }

  Enable::VERBOSITY = 0;

  auto *se = Fun4AllServer::instance();
  se->Verbosity(0);
  auto *rc = recoConsts::instance();
  rc->set_StringFlag("CDB_GLOBALTAG", cdbtag);
  rc->set_uint64Flag("TIMESTAMP", run_number);
  CDBInterface::instance()->Verbosity(0);
  se->registerSubsystem(new FlagHandler());

  auto *in = new Fun4AllDstInputManager("DSTINPUT");
  for (const auto &file : files)
  {
    in->AddFile(file);
  }
  se->registerInputManager(in);
  auto *ingeom = new Fun4AllRunNodeInputManager("DST_GEO");
  ingeom->AddFile(CDBInterface::instance()->getUrl("calo_geo"));
  se->registerInputManager(ingeom);

  // minimum bias with the simulation scales
  if (mb_classifier)
  {
    auto *mb = new MinimumBiasClassifier();
    mb->setIsSim(true);
    if (!centrality_dir.empty())
    {
      mb->setOverwriteScale(centrality_dir + "/scales/cdb_centrality_scale_1.root");
      mb->setOverwriteVtx(centrality_dir + "/vertexscales/cdb_centrality_vertex_scale_1.root");
    }
    se->registerSubsystem(mb);
  }

  // EMCal retowered onto the HCal grid (<tower_prefix>_CEMC_RETOWER)
  if (step != "knee")
  {
    auto *rcemc = new RetowerCEMC();
    rcemc->set_towerinfo(true);
    rcemc->set_frac_cut(1.0);
    rcemc->set_do_rescale(false);
    rcemc->set_towerNodePrefix(tower_prefix);
    se->registerSubsystem(rcemc);
  }

  RhoUECalibBase *maker = nullptr;
  if (step == "knee")
  {
    maker = new MbdChargeHistMaker(outfile);
  }
  else if (step == "smap")
  {
    maker = new TowerShapeMapMaker(outfile);
  }
  else
  {
    // rho per layer exactly as in HIJetReco.C (MULT, 2 seeds omitted); "ue2": with the second pass
    RhoUECalibRho(tower_prefix, tower_shape_payload, seed_abs_eta, step == "ue2" ? pass1_ue_payload : "");
    maker = new RhoUECalibMaker(outfile);
  }
  maker->set_vertex_type(GlobalVertex::MBD);
  maker->set_tower_prefix(tower_prefix);
  if (!knee_table.empty())
  {
    maker->set_knee_table(knee_table);
  }
  if (se->registerSubsystem(maker) != 0)  // e.g. an unreadable knee table: the module would not run
  {
    std::cout << "Fun4All_RhoUECalib_Sim: ERROR, " << maker->Name() << " not registered" << std::endl;
    gSystem->Exit(1);
  }

  // a job that was aborted or could not open all its input must not count as done (the batch wrapper
  // checks the exit code). The return code alone does not tell an abort from the end of the input (-1 per
  // input manager, so -2 = ABORTRUN for two): an abort leaves the input open, the end of the input closes it
  const int ret = se->run(nEvents);
  bool ok = !(ret != 0 && in->IsOpen());
  for (auto *manager : {in})
  {
    const auto opened = manager->FileOpenListBeginEnd();
    const auto nopened = std::distance(opened.first, opened.second);
    if (nopened == 0 || (nEvents <= 0 && nopened != static_cast<long>(files.size())))
    {
      std::cout << "Fun4All_RhoUECalib_Sim: " << manager->Name() << " opened " << nopened << " of " << files.size() << " input files" << std::endl;
      ok = false;
    }
  }
  se->End();
  delete se;
  if (!ok)
  {
    std::cout << "Fun4All_RhoUECalib_Sim: ERROR, incomplete job (run return code " << ret << ")" << std::endl;
    gSystem->Exit(1);
  }
  std::cout << "Done4All" << std::endl;
  gSystem->Exit(0);
}

#endif
