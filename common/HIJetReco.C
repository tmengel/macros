#ifndef MACRO_HIJETRECO_C
#define MACRO_HIJETRECO_C

#include <GlobalVariables.C>

#include <g4jets/TruthJetInput.h>

#include <globalvertex/GlobalVertex.h>

#include <jetbackground/CopyAndSubtractJets.h>
#include <jetbackground/DetermineEventRho.h>
#include <jetbackground/DetermineTowerBackground.h>
#include <jetbackground/DetermineTowerRho.h>
#include <jetbackground/FastJetAlgoSub.h>
#include <jetbackground/RetowerCEMC.h>
#include <jetbackground/SubtractTowers.h>
#include <jetbackground/SubtractTowersCS.h>
#include <jetbackground/TowerRho.h>
#include <jetbackground/TowerRhoToBackground.h>
#include <jetbackground/TowerRhov1.h>

#include <jetbase/FastJetOptions.h>
#include <jetbase/JetReco.h>
#include <jetbase/TowerJetInput.h>
#include <jetbase/TrackJetInput.h>

#include <particleflowreco/ParticleFlowJetInput.h>

#include <eventplaneinfo/EventPlaneReco.h>
#include <eventplaneinfo/Eventplaneinfo.h>

#include <ffamodules/CDBInterface.h>

#include <fun4all/Fun4AllServer.h>

#include <cmath>
#include <format>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

R__LOAD_LIBRARY(libg4jets.so)
R__LOAD_LIBRARY(libglobalvertex.so)
R__LOAD_LIBRARY(libjetbackground.so)
R__LOAD_LIBRARY(libjetbase.so)
R__LOAD_LIBRARY(libparticleflow.so)
R__LOAD_LIBRARY(libeventplaneinfo.so)
R__LOAD_LIBRARY(libffamodules.so)

// ----------------------------------------------------------------------------
//! General options for background-subtracted jet reconstruction
// ----------------------------------------------------------------------------
namespace Enable
{
  bool HIJETS = false;        ///< do HI jet reconstruction
  int HIJETS_VERBOSITY = 0;   ///< verbosity
  bool HIJETS_MC = false;     ///< is simulation
  bool HIJETS_TRUTH = false;  ///< make truth jets
  bool HIJETS_TOWER = true;   ///< make tower jets
  bool HIJETS_TRACK = false;  ///< make track jets
  bool HIJETS_PFLOW = false;  ///< make particle flow jets
}  // namespace Enable

// ----------------------------------------------------------------------------
//! Options specific to background-subtracted jet reconstruction
// ----------------------------------------------------------------------------
namespace HIJETS
{
  // do_flow = 0 --noflow
  // do_flow = 1 --psi2 derived from calo
  // do_flow = 2 --psi2 derived from HIJING
  // do_flow = 3 --psi2 derived from sEPD
  int do_flow = 0;

  ///! do constituent subtraction
  bool do_CS = false;

  ///! turn on/off functionality only relevant for
  ///! nucleon collisions
  bool is_pp = true;

  ///! sets prefix of nodes to use as tower jet
  ///! input
  std::string tower_prefix = "TOWERINFO_CALIB";

  ///! turn on/off vertex specification
  bool do_vertex_type = true;

  ///! if specifying vertex, set vertex
  ///! to use to this one
  GlobalVertex::VTXTYPE vertex_type = GlobalVertex::MBD;

  ///! Base fastjet options to use. Note that the
  ///! resolution parameter will be overwritten
  ///! to R = 0.2, 0.3, 0.4, and 0.5
  FastJetOptions fj_opts({Jet::ANTIKT, JET_R, 0.4, VERBOSITY, static_cast<float>(Enable::HIJETS_VERBOSITY)});

  ///! sets jet node name
  std::string jet_node = "ANTIKT";

  ///! sets prefix of nodes to store jets
  std::string algo_prefix = "AntiKt";

  ///! also make jets from rho-subtracted towers (requires Enable::HIJETS_TOWER):
  ///!   DetermineTowerRho (one per layer) -> TowerRhoToBackground -> SubtractTowers
  ///! The subtracted towers are written to <rho_sub_prefix>_CEMC_RETOWER_SUB1,
  ///! <rho_sub_prefix>_HCALIN_SUB1 and <rho_sub_prefix>_HCALOUT_SUB1, and the jets
  ///! to <algo_prefix>_Tower_r0X_RhoSub
  bool do_rho_sub = false;

  ///! rho method used for the subtraction (TowerRho::Method::MULT or AREA)
  TowerRho::Method rho_sub_method = TowerRho::Method::MULT;

  ///! prefix of the rho-subtracted tower nodes
  std::string rho_sub_prefix = "TOWERINFO_RHOSUB";

  ///! UE model of the rho subtraction: AFFINE (UE = alpha x + beta per tower, with
  ///! x = rho cosh(eta); default), MULTIPLICATIVE (w x) or NONE (uncalibrated, UE = x)
  enum class RhoSubModel
  {
    AFFINE,
    MULTIPLICATIVE,
    NONE
  };
  RhoSubModel rho_sub_model = RhoSubModel::AFFINE;

  ///! eta-shape calibration payload of the UE model (CDBHistos: w, alpha, beta per layer,
  ///! eta strip, vertex z and Q'): a CDB tag, or a direct file path (wins if set)
  std::string rho_sub_eta_calib_tag = "JET_RHO_UE_CALIB";
  std::string rho_sub_eta_calib_path;

  ///! tower shape map (s-map) for the seed jets of the per-layer rho ("seed only"), on by
  ///! default; the eta-shape calibration must be made with the same setting. Payload: a CDB
  ///! tag, or a direct file path (wins if set)
  bool rho_sub_tower_shape = true;
  std::string rho_sub_tower_shape_tag = "JET_RHO_TOWER_SHAPE";
  std::string rho_sub_tower_shape_path;

  ///! MBD charge knee Q_knee of the run, the scale of Q' = (q_S + q_N) / Q_knee in both payloads:
  ///! a per-run CDBTTree payload. With the payloads from the CDB it comes from the CDB tag; with
  ///! payloads from file paths from the payloads' own per-run table, unless a path is set here
  ///! (one payload, or a directory of mbdq_knee_<run>.root). A run without a knee falls back to
  ///! the payloads' table, then to the dataset default (median knee of the calibration runs)
  std::string rho_sub_knee_tag = "JET_RHO_MBDQ_KNEE";
  std::string rho_sub_knee_path;

  ///! SubtractTowers and CopyAndSubtractJets (all chains): scale the EMCal UE of a retowered tower by its live
  ///! fraction (1 - dead, from RetowerCEMC), renormalized per eta ring, so a partly dead tower
  ///! no longer loses a full tower of UE; on by default (set false for the old behavior)
  bool ue_live_fraction = true;

  ///! RetowerCEMC: flag fully masked retowered towers as bad in every eta ring (all chains). Off by default:
  ///! in 13 of the 24 rings they stay good with zero energy (rounding of the dead fraction). The rho UE payload
  ///! must be made with the same setting (Fun4All_RhoUECalib.C runs with it off)
  bool retower_mask_fully_dead = false;

  ///! second rho pass, on by default (MULT method only; off for any other): the chain above runs
  ///! once (pass 1, own nodes: rho TowerRho_<layer>_<method>_Pass1, background
  ///! TowerInfoBackground_RhoSubPass1, towers <rho_sub_prefix>PASS1_..._SUB1, R = 0.2 jets
  ///! <algo_prefix>_Tower_r02_RhoSubPass1). A second DetermineTowerRho per layer then takes the
  ///! background jets of pass 1 without the towers within rho_sub_exclusion_dr of a pass-1 R = 0.2
  ///! jet above rho_sub_exclusion_pt, chooses the hardest again and gives the rho that is
  ///! subtracted from all towers (TowerRho_<layer>_<method>, TowerInfoBackground_RhoSub and the
  ///! output nodes as without the second pass). Both passes use the same eta-shape payload, which
  ///! must be derived with the second pass on (step "ue2" of the rho UE calibration)
  bool rho_sub_second_pass = true;
  float rho_sub_exclusion_pt = 7.0;
  float rho_sub_exclusion_dr = 0.4;
  ///! second pass from the pass-1 background jets without the excluded towers, hardest chosen
  ///! again (default, ~1 ms per event); false = cluster the remaining towers again (~19 ms)
  bool rho_sub_reuse_jets = true;

  // flow modulation of the rho background, same codes as do_flow (separate switch)
  // rho_sub_flow = 0 --noflow
  // rho_sub_flow = 1 --psi2 derived from calo
  // rho_sub_flow = 2 --psi2 derived from HIJING
  // rho_sub_flow = 3 --psi2 derived from sEPD
  // v2 = second harmonic of the unsubtracted towers projected on psi2, without the towers near the
  // pass-1 R = 0.2 jets above rho_sub_exclusion_pt (second pass; no exclusion with one pass). An event
  // without a plane is subtracted without modulation. The UE payloads do not depend on it
  int rho_sub_flow = 0;
  ///! modulate pass 1 too (default off: pass 1 only finds the jets to leave out)
  bool rho_sub_flow_pass1 = false;
  ///! towers left out of the v2 fit: pT threshold and dR of the pass-1 R = 0.2 jets, < 0 = rho_sub_exclusion_pt / _dr
  ///! (default). These four change neither rho nor its payloads (unless rho_sub_flow_pass1 is on)
  float rho_sub_flow_exclusion_pt = -1;
  float rho_sub_flow_exclusion_dr = -1;
  ///! v2 fit: partly dead retowered EMCal towers enter with their live area, as ue_live_fraction subtracts them (default off: as full towers)
  bool rho_sub_flow_live_area = false;
  ///! no modulation above this centrality in percent (needs CentralityInfo; without it no modulation); < 0 = no limit (default)
  int rho_sub_flow_max_centrality = -1;
  ///! register EventPlaneReco for rho_sub_flow = 3 or flow_variant_mode = 3 (set false when the input DST already has
  ///! the EventplaneinfoMap, e.g. DST_EMBEDCALO; not registered again when do_flow = 3 made it)
  bool rho_sub_eventplane_reco = true;

  ///! data with rho_sub_flow = 3: no flow modulation of the rho background when the CDB has no sEPD event-plane
  ///! calibration (SEPD_EventPlaneCalib) for the run. EventPlaneReco then gives the raw, not flat plane. Off by
  ///! default (raw plane used). Looked up once in HIJetReco(), with the CDB tag and time stamp EventPlaneReco uses;
  ///! not for simulation (Enable::HIJETS_MC), where no calibration exists. Leave it off if your EventPlaneReco gets
  ///! its calibration from a file (set_directURL_EventPlaneCalib). The iterative subtraction is not changed
  bool rho_sub_flow_require_calib = false;

  ///! seed jet acceptance of the per-layer rho: < 0 = the tower eta range shrunk by R
  ///! (default), else |eta_jet| < value (the calibration must be made with the same setting)
  float rho_sub_seed_abs_eta = -1;

  ///! also run the iterative subtraction with flow modulation flow_variant_mode next to the one
  ///! of do_flow, on its own nodes (requires Enable::HIJETS_TOWER): backgrounds
  ///! TowerInfoBackground_Sub1Flow / _Sub2Flow, seeds AntiKt_TowerInfo_HIRecoSeedsSubFlow_r02,
  ///! towers <flow_variant_prefix>_CEMC_RETOWER_SUB1 / _HCALIN_SUB1 / _HCALOUT_SUB1 and jets
  ///! <algo_prefix>_Tower_r0X_Sub1Flow
  bool do_flow_variant = false;
  int flow_variant_mode = 1;
  std::string flow_variant_prefix = "TOWERINFO_FLOW";

  ///! also make jets from the unsubtracted towers: <algo_prefix>_Tower_r0X_Raw
  bool do_raw_jets = false;

  ///! sets the embedding g4 flag used to determine which particles are classified as 'truth' in MakeHITruthJets
  ///! if you don't know what this is, you probably don't need to change it
  ///! 0 = all particles (use for all g4particles !not useful for HIJING+Pythia samples)
  ///! 1 = pythia/herwig particles only (use for pythia/herwig jets in HIJING+Pythia samples)
  ///! 2 = pythia particles from the HIJING+Pythia samples (use for pythia jets in HIJING+Pythia samples)
  ///! negative values are typically background particles (HIJING particles)
  int embedding_flag = 1;

  ///! enumerates reconstructed resolution
  ///! parameters
  enum Res
  {
    R02 = 0,
    R03 = 1,
    R04 = 2,
    R05 = 3
  };

  // --------------------------------------------------------------------------
  //! Helper method to generate releveant FastJet algorithms
  // --------------------------------------------------------------------------
  FastJetAlgoSub *GetFJAlgo(const float reso)
  {
    // grab current options & update
    // reso parameter
    FastJetOptions opts = fj_opts;
    opts.jet_R = reso;

    // create new algorithm
    return new FastJetAlgoSub(opts);

  }  // end 'GetFJAlgo()'
}  // namespace HIJETS

// ----------------------------------------------------------------------------
//! Make jets out of appropriate truth particles
// ----------------------------------------------------------------------------
void MakeHITruthJets()
{
  // set verbosity
  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);

  //---------------
  // Fun4All server
  //---------------
  Fun4AllServer *se = Fun4AllServer::instance();

  // if making track jets, make truth jets out of only charged particles
  if (Enable::HIJETS_TRACK)
  {
    // configure truth jet input for charged particles
    TruthJetInput *ctji = new TruthJetInput(Jet::SRC::CHARGED_PARTICLE);
    ctji->add_embedding_flag(HIJETS::embedding_flag);  // changes depending on signal vs. embedded

    // book jet reconstruction on chargedparticles
    JetReco *chargedtruthjetreco = new JetReco();
    chargedtruthjetreco->add_input(ctji);
    chargedtruthjetreco->add_algo(HIJETS::GetFJAlgo(0.2), HIJETS::algo_prefix + "_ChargedTruth_r02");
    chargedtruthjetreco->add_algo(HIJETS::GetFJAlgo(0.3), HIJETS::algo_prefix + "_ChargedTruth_r03");
    chargedtruthjetreco->add_algo(HIJETS::GetFJAlgo(0.4), HIJETS::algo_prefix + "_ChargedTruth_r04");
    chargedtruthjetreco->add_algo(HIJETS::GetFJAlgo(0.5), HIJETS::algo_prefix + "_ChargedTruth_r05");
    chargedtruthjetreco->set_algo_node(HIJETS::jet_node);
    chargedtruthjetreco->set_input_node("TRUTH");
    chargedtruthjetreco->Verbosity(verbosity);
    se->registerSubsystem(chargedtruthjetreco);
  }

  // if making tower or pflow jets, make truth jets out of all particles
  if (Enable::HIJETS_TOWER || Enable::HIJETS_PFLOW)
  {
    // configure truth jet input for all particles
    TruthJetInput *tji = new TruthJetInput(Jet::PARTICLE);
    tji->add_embedding_flag(HIJETS::embedding_flag);  // changes depending on signal vs. embedded

    // book jet reconstruction on all particles
    JetReco *truthjetreco = new JetReco();
    truthjetreco->add_input(tji);
    truthjetreco->add_algo(HIJETS::GetFJAlgo(0.2), HIJETS::algo_prefix + "_Truth_r02");
    truthjetreco->add_algo(HIJETS::GetFJAlgo(0.3), HIJETS::algo_prefix + "_Truth_r03");
    truthjetreco->add_algo(HIJETS::GetFJAlgo(0.4), HIJETS::algo_prefix + "_Truth_r04");
    truthjetreco->add_algo(HIJETS::GetFJAlgo(0.5), HIJETS::algo_prefix + "_Truth_r05");
    truthjetreco->set_algo_node(HIJETS::jet_node);
    truthjetreco->set_input_node("TRUTH");
    truthjetreco->Verbosity(verbosity);
    se->registerSubsystem(truthjetreco);
  }

  // exit back to HIJetReco()
  return;
}

// ----------------------------------------------------------------------------
//! Make jets out of subtracted towers
// ----------------------------------------------------------------------------
void MakeHITowerJets()
{
  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);

  //---------------
  // Fun4All server
  //---------------
  Fun4AllServer *se = Fun4AllServer::instance();

  if (HIJETS::do_flow == 3)
  {
    EventPlaneReco *epreco = new EventPlaneReco();
    se->registerSubsystem(epreco);
  }

  RetowerCEMC *rcemc = new RetowerCEMC();
  rcemc->Verbosity(verbosity);
  rcemc->set_towerinfo(true);
  rcemc->set_frac_cut(1);  // fraction of retower that must be masked to mask the full retower. 1=do not apply extra masking
  rcemc->set_mask_fully_dead(HIJETS::retower_mask_fully_dead);
  rcemc->set_do_rescale(false); // scale the retowered towers up to account for dead area? 
  rcemc->set_towerNodePrefix(HIJETS::tower_prefix);
  se->registerSubsystem(rcemc);

  JetReco *towerjetreco = new JetReco();
  TowerJetInput *incemc = new TowerJetInput(Jet::CEMC_TOWERINFO_RETOWER, HIJETS::tower_prefix);
  TowerJetInput *inihcal = new TowerJetInput(Jet::HCALIN_TOWERINFO, HIJETS::tower_prefix);
  TowerJetInput *inohcal = new TowerJetInput(Jet::HCALOUT_TOWERINFO, HIJETS::tower_prefix);
  if (HIJETS::do_vertex_type)
  {
    incemc->set_GlobalVertexType(HIJETS::vertex_type);
    inihcal->set_GlobalVertexType(HIJETS::vertex_type);
    inohcal->set_GlobalVertexType(HIJETS::vertex_type);
  }
  towerjetreco->add_input(incemc);
  towerjetreco->add_input(inihcal);
  towerjetreco->add_input(inohcal);
  towerjetreco->add_algo(HIJETS::GetFJAlgo(0.2), HIJETS::algo_prefix + "_TowerInfo_HIRecoSeedsRaw_r02");
  towerjetreco->set_algo_node(HIJETS::jet_node);
  towerjetreco->set_input_node("TOWER");
  towerjetreco->Verbosity(verbosity);
  se->registerSubsystem(towerjetreco);

  DetermineTowerBackground *dtb = new DetermineTowerBackground();
  dtb->SetBackgroundOutputName("TowerInfoBackground_Sub1");
  dtb->SetFlow(HIJETS::do_flow);
  dtb->SetSeedType(0);
  dtb->SetSeedJetD(3);
  // dtb->set_towerinfo(true);
  dtb->Verbosity(verbosity);
  dtb->set_towerNodePrefix(HIJETS::tower_prefix);
  se->registerSubsystem(dtb);

  CopyAndSubtractJets *casj = new CopyAndSubtractJets();
  casj->set_ue_live_fraction(HIJETS::ue_live_fraction);
  casj->SetFlowModulation(HIJETS::do_flow);
  casj->Verbosity(verbosity);
  casj->set_towerNodePrefix(HIJETS::tower_prefix);
  se->registerSubsystem(casj);

  DetermineTowerBackground *dtb2 = new DetermineTowerBackground();
  dtb2->SetBackgroundOutputName("TowerInfoBackground_Sub2");
  dtb2->SetFlow(HIJETS::do_flow);
  dtb2->SetSeedType(1);
  dtb2->SetSeedJetPt(7);
  dtb2->Verbosity(verbosity);
  // dtb2->set_towerinfo(true);
  dtb2->set_towerNodePrefix(HIJETS::tower_prefix);
  se->registerSubsystem(dtb2);

  SubtractTowers *st = new SubtractTowers();
  st->set_ue_live_fraction(HIJETS::ue_live_fraction);
  st->SetFlowModulation(HIJETS::do_flow);
  st->Verbosity(verbosity);
  st->set_towerNodePrefix(HIJETS::tower_prefix);
  se->registerSubsystem(st);

  towerjetreco = new JetReco();
  incemc = new TowerJetInput(Jet::CEMC_TOWERINFO_SUB1, HIJETS::tower_prefix);
  inihcal = new TowerJetInput(Jet::HCALIN_TOWERINFO_SUB1, HIJETS::tower_prefix);
  inohcal = new TowerJetInput(Jet::HCALOUT_TOWERINFO_SUB1, HIJETS::tower_prefix);
  if (HIJETS::do_vertex_type)
  {
    incemc->set_GlobalVertexType(HIJETS::vertex_type);
    inihcal->set_GlobalVertexType(HIJETS::vertex_type);
    inohcal->set_GlobalVertexType(HIJETS::vertex_type);
  }
  towerjetreco->add_input(incemc);
  towerjetreco->add_input(inihcal);
  towerjetreco->add_input(inohcal);
  towerjetreco->add_algo(HIJETS::GetFJAlgo(0.2), HIJETS::algo_prefix + "_Tower_r02_Sub1");
  towerjetreco->add_algo(HIJETS::GetFJAlgo(0.3), HIJETS::algo_prefix + "_Tower_r03_Sub1");
  towerjetreco->add_algo(HIJETS::GetFJAlgo(0.4), HIJETS::algo_prefix + "_Tower_r04_Sub1");
  towerjetreco->add_algo(HIJETS::GetFJAlgo(0.5), HIJETS::algo_prefix + "_Tower_r05_Sub1");
  towerjetreco->set_algo_node(HIJETS::jet_node);
  towerjetreco->set_input_node("TOWER");
  towerjetreco->Verbosity(verbosity);
  se->registerSubsystem(towerjetreco);

  return;
}

// ----------------------------------------------------------------------------
//! Iterative subtraction with flow modulation next to the one of MakeHITowerJets() (must run
//! after it: uses its raw seed jets and the retowered EMCal), on its own nodes
// ----------------------------------------------------------------------------
void MakeHIFlowVariantTowerJets()
{
  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);
  Fun4AllServer *se = Fun4AllServer::instance();

  // the event plane must be there before the variant runs (do_flow = 3 registered it already)
  if (HIJETS::flow_variant_mode == 3 && HIJETS::rho_sub_eventplane_reco && HIJETS::do_flow != 3)
  {
    se->registerSubsystem(new EventPlaneReco("EventPlaneReco_FlowVariant"));
  }

  const std::string bkg1 = "TowerInfoBackground_Sub1Flow";
  const std::string bkg2 = "TowerInfoBackground_Sub2Flow";
  const std::string subseeds = HIJETS::algo_prefix + "_TowerInfo_HIRecoSeedsSubFlow_r02";

  DetermineTowerBackground *dtb = new DetermineTowerBackground("DetermineTowerBackground_Sub1Flow");
  dtb->SetBackgroundOutputName(bkg1);
  dtb->SetFlow(HIJETS::flow_variant_mode);
  dtb->SetSeedType(0);
  dtb->SetSeedJetD(3);
  dtb->set_jetnode(HIJETS::algo_prefix + "_TowerInfo_HIRecoSeedsRaw_r02");
  dtb->Verbosity(verbosity);
  dtb->set_towerNodePrefix(HIJETS::tower_prefix);
  se->registerSubsystem(dtb);

  CopyAndSubtractJets *casj = new CopyAndSubtractJets("CopyAndSubtractJets_Flow");
  casj->set_ue_live_fraction(HIJETS::ue_live_fraction);
  casj->SetFlowModulation(HIJETS::flow_variant_mode);
  casj->Verbosity(verbosity);
  casj->set_towerNodePrefix(HIJETS::tower_prefix);
  casj->set_background_node(bkg1);
  casj->set_subseed_node(subseeds);
  se->registerSubsystem(casj);

  DetermineTowerBackground *dtb2 = new DetermineTowerBackground("DetermineTowerBackground_Sub2Flow");
  dtb2->SetBackgroundOutputName(bkg2);
  dtb2->SetFlow(HIJETS::flow_variant_mode);
  dtb2->SetSeedType(1);
  dtb2->SetSeedJetPt(7);
  dtb2->set_jetnode(subseeds);
  dtb2->Verbosity(verbosity);
  dtb2->set_towerNodePrefix(HIJETS::tower_prefix);
  se->registerSubsystem(dtb2);

  SubtractTowers *st = new SubtractTowers("SubtractTowers_Flow");
  st->set_ue_live_fraction(HIJETS::ue_live_fraction);
  st->SetFlowModulation(HIJETS::flow_variant_mode);
  st->Verbosity(verbosity);
  st->set_towerNodePrefix(HIJETS::tower_prefix);
  st->set_inputTowerBackgroundNode(bkg2);
  st->set_emcal_output_node(HIJETS::flow_variant_prefix + "_CEMC_RETOWER_SUB1");
  st->set_ihcal_output_node(HIJETS::flow_variant_prefix + "_HCALIN_SUB1");
  st->set_ohcal_output_node(HIJETS::flow_variant_prefix + "_HCALOUT_SUB1");
  se->registerSubsystem(st);

  JetReco *towerjetreco = new JetReco("TowerJetReco_Sub1Flow");
  TowerJetInput *incemc = new TowerJetInput(Jet::CEMC_TOWERINFO_SUB1, HIJETS::flow_variant_prefix);
  TowerJetInput *inihcal = new TowerJetInput(Jet::HCALIN_TOWERINFO_SUB1, HIJETS::flow_variant_prefix);
  TowerJetInput *inohcal = new TowerJetInput(Jet::HCALOUT_TOWERINFO_SUB1, HIJETS::flow_variant_prefix);
  if (HIJETS::do_vertex_type)
  {
    incemc->set_GlobalVertexType(HIJETS::vertex_type);
    inihcal->set_GlobalVertexType(HIJETS::vertex_type);
    inohcal->set_GlobalVertexType(HIJETS::vertex_type);
  }
  towerjetreco->add_input(incemc);
  towerjetreco->add_input(inihcal);
  towerjetreco->add_input(inohcal);
  for (const auto &[r, tag] : std::vector<std::pair<float, std::string>>{{0.2, "r02"}, {0.3, "r03"}, {0.4, "r04"}, {0.5, "r05"}})
  {
    towerjetreco->add_algo(HIJETS::GetFJAlgo(r), std::format("{}_Tower_{}_Sub1Flow", HIJETS::algo_prefix, tag));
  }
  towerjetreco->set_algo_node(HIJETS::jet_node);
  towerjetreco->set_input_node("TOWER");
  towerjetreco->Verbosity(verbosity);
  se->registerSubsystem(towerjetreco);
}

// ----------------------------------------------------------------------------
//! Jets from the unsubtracted towers (must run after MakeHITowerJets(): retowered EMCal)
// ----------------------------------------------------------------------------
void MakeHIRawTowerJets()
{
  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);
  Fun4AllServer *se = Fun4AllServer::instance();

  JetReco *towerjetreco = new JetReco("TowerJetReco_Raw");
  TowerJetInput *incemc = new TowerJetInput(Jet::CEMC_TOWERINFO_RETOWER, HIJETS::tower_prefix);
  TowerJetInput *inihcal = new TowerJetInput(Jet::HCALIN_TOWERINFO, HIJETS::tower_prefix);
  TowerJetInput *inohcal = new TowerJetInput(Jet::HCALOUT_TOWERINFO, HIJETS::tower_prefix);
  if (HIJETS::do_vertex_type)
  {
    incemc->set_GlobalVertexType(HIJETS::vertex_type);
    inihcal->set_GlobalVertexType(HIJETS::vertex_type);
    inohcal->set_GlobalVertexType(HIJETS::vertex_type);
  }
  towerjetreco->add_input(incemc);
  towerjetreco->add_input(inihcal);
  towerjetreco->add_input(inohcal);
  for (const auto &[r, tag] : std::vector<std::pair<float, std::string>>{{0.2, "r02"}, {0.3, "r03"}, {0.4, "r04"}, {0.5, "r05"}})
  {
    towerjetreco->add_algo(HIJETS::GetFJAlgo(r), std::format("{}_Tower_{}_Raw", HIJETS::algo_prefix, tag));
  }
  towerjetreco->set_algo_node(HIJETS::jet_node);
  towerjetreco->set_input_node("TOWER");
  towerjetreco->Verbosity(verbosity);
  se->registerSubsystem(towerjetreco);
}

// ----------------------------------------------------------------------------
//! Make jets out of rho-subtracted towers. Must run after MakeHITowerJets(),
//! which registers RetowerCEMC.
// ----------------------------------------------------------------------------
void MakeHIRhoSubTowerJets()
{
  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);

  //---------------
  // Fun4All server
  //---------------
  Fun4AllServer *se = Fun4AllServer::instance();

  const std::string method = TowerRhov1::get_method_string(HIJETS::rho_sub_method);
  const std::vector<std::pair<Jet::SRC, std::string>> layers = {
      {Jet::CEMC_TOWERINFO_RETOWER, "CEMC"},
      {Jet::HCALIN_TOWERINFO, "HCALIN"},
      {Jet::HCALOUT_TOWERINFO, "HCALOUT"}};

  // the second pass removes towers from the background jets: multiplicity method only
  bool second_pass = HIJETS::rho_sub_second_pass;
  if (second_pass && HIJETS::rho_sub_method != TowerRho::Method::MULT)
  {
    std::cout << "MakeHIRhoSubTowerJets: the second rho pass needs the MULT method, running one pass" << std::endl;
    second_pass = false;
  }
  const std::string pass1 = second_pass ? "_Pass1" : "";
  const std::string excl_jets = HIJETS::algo_prefix + "_Tower_r02_RhoSubPass1";

  // rho per layer -> TowerRho_<layer>_<method><tag> (background jets in <rho node>_SeedJets);
  // exclude: the second pass, on the background jets of pass 1
  auto add_rho = [&](const std::string &tag, const bool exclude)
  {
    for (const auto &[src, layer] : layers)
    {
      DetermineTowerRho *rhoCalc = new DetermineTowerRho(std::format("DetermineTowerRho{}_{}", tag, layer));
      // the estimator of the rho UE subtraction (signed sum, background jets written), also the module default
      rhoCalc->set_estimator(DetermineTowerRho::Estimator::SIGNED_SUM);
      rhoCalc->add_method(HIJETS::rho_sub_method, std::format("TowerRho_{}_{}{}", layer, method, tag));
      TowerJetInput *rho_in = new TowerJetInput(src, HIJETS::tower_prefix);
      if (HIJETS::do_vertex_type)
      {
        rho_in->set_GlobalVertexType(HIJETS::vertex_type);
      }
      rhoCalc->add_input(rho_in);
      // tower shape map for the seed jets, and the seed acceptance
      if (HIJETS::rho_sub_tower_shape)
      {
        if (!HIJETS::rho_sub_tower_shape_path.empty())
        {
          rhoCalc->set_tower_shape_path(HIJETS::rho_sub_tower_shape_path);
        }
        else
        {
          rhoCalc->set_tower_shape_cdb_tag(HIJETS::rho_sub_tower_shape_tag);
        }
        if (!HIJETS::rho_sub_knee_path.empty())
        {
          rhoCalc->set_mbd_knee_path(HIJETS::rho_sub_knee_path);
        }
        else if (HIJETS::rho_sub_tower_shape_path.empty())
        {
          rhoCalc->set_mbd_knee_cdb_tag(HIJETS::rho_sub_knee_tag);
        }
      }
      if (HIJETS::rho_sub_seed_abs_eta >= 0)
      {
        rhoCalc->set_jet_abs_eta(HIJETS::rho_sub_seed_abs_eta);
      }
      if (HIJETS::do_vertex_type)
      {
        rhoCalc->set_vertex_type(HIJETS::vertex_type);
      }
      if (exclude)
      {
        rhoCalc->set_exclusion_jets(excl_jets, HIJETS::rho_sub_exclusion_pt, HIJETS::rho_sub_exclusion_dr);
        if (HIJETS::rho_sub_reuse_jets)
        {
          rhoCalc->set_background_jets(std::format("TowerRho_{}_{}{}_SeedJets", layer, method, pass1));
        }
      }
      rhoCalc->Verbosity(verbosity);
      se->registerSubsystem(rhoCalc);
    }
  };

  // the three rho values of <tag> -> TowerBackground -> subtracted towers <prefix>_..._SUB1
  // (separate nodes, so the HI _SUB1 towers are untouched) -> jets <algo_prefix>_Tower_r0X_<name>
  auto add_sub = [&](const std::string &tag, const std::string &name, const std::string &prefix, const std::vector<float> &radii, const bool flow)
  {
    TowerRhoToBackground *rho2bkg = new TowerRhoToBackground("TowerRhoToBackground_" + name);
    rho2bkg->set_emcal_rho_node("TowerRho_CEMC_" + method + tag);
    rho2bkg->set_ihcal_rho_node("TowerRho_HCALIN_" + method + tag);
    rho2bkg->set_ohcal_rho_node("TowerRho_HCALOUT_" + method + tag);
    rho2bkg->set_background_node("TowerInfoBackground_" + name);
    if (HIJETS::do_vertex_type)
    {
      rho2bkg->set_vertex_type(HIJETS::vertex_type);
    }
    // UE model: calibrated (affine or multiplicative) from the payload, or uncalibrated
    if (HIJETS::rho_sub_model != HIJETS::RhoSubModel::NONE)
    {
      if (!HIJETS::rho_sub_eta_calib_path.empty())
      {
        rho2bkg->set_eta_calib_path(HIJETS::rho_sub_eta_calib_path);
      }
      else
      {
        rho2bkg->set_eta_calib_cdb_tag(HIJETS::rho_sub_eta_calib_tag);
      }
      if (!HIJETS::rho_sub_knee_path.empty())
      {
        rho2bkg->set_mbd_knee_path(HIJETS::rho_sub_knee_path);
      }
      else if (HIJETS::rho_sub_eta_calib_path.empty())
      {
        rho2bkg->set_mbd_knee_cdb_tag(HIJETS::rho_sub_knee_tag);
      }
      if (tag.empty())  // pass 1 reads the same payload: one check
      {
        rho2bkg->set_rho_passes(second_pass ? 2 : 1);
      }
      rho2bkg->set_calib_model(HIJETS::rho_sub_model == HIJETS::RhoSubModel::AFFINE ? TowerRhoToBackground::CalibModel::AFFINE : TowerRhoToBackground::CalibModel::MULTIPLICATIVE);
    }
    if (flow)
    {
      rho2bkg->set_flow(HIJETS::rho_sub_flow);
      // v2 from the towers that are subtracted
      rho2bkg->set_flow_tower_nodes(HIJETS::tower_prefix + "_CEMC_RETOWER", HIJETS::tower_prefix + "_HCALIN", HIJETS::tower_prefix + "_HCALOUT");
      if (second_pass && tag.empty())
      {
        rho2bkg->add_flow_exclusion_jets(excl_jets,
                                         HIJETS::rho_sub_flow_exclusion_pt < 0 ? HIJETS::rho_sub_exclusion_pt : HIJETS::rho_sub_flow_exclusion_pt,
                                         HIJETS::rho_sub_flow_exclusion_dr < 0 ? HIJETS::rho_sub_exclusion_dr : HIJETS::rho_sub_flow_exclusion_dr);
      }
      rho2bkg->set_flow_live_area(HIJETS::rho_sub_flow_live_area);
      rho2bkg->set_flow_max_centrality(HIJETS::rho_sub_flow_max_centrality);
    }
    rho2bkg->Verbosity(verbosity);
    se->registerSubsystem(rho2bkg);

    SubtractTowers *st = new SubtractTowers("SubtractTowers_" + name);
    st->SetFlowModulation(flow);
    st->set_ue_live_fraction(HIJETS::ue_live_fraction);
    st->set_towerNodePrefix(HIJETS::tower_prefix);
    st->set_inputTowerBackgroundNode("TowerInfoBackground_" + name);
    st->set_emcal_output_node(prefix + "_CEMC_RETOWER_SUB1");
    st->set_ihcal_output_node(prefix + "_HCALIN_SUB1");
    st->set_ohcal_output_node(prefix + "_HCALOUT_SUB1");
    st->Verbosity(verbosity);
    se->registerSubsystem(st);

    JetReco *towerjetreco = new JetReco("TowerJetReco_" + name);
    for (const auto src : {Jet::CEMC_TOWERINFO_SUB1, Jet::HCALIN_TOWERINFO_SUB1, Jet::HCALOUT_TOWERINFO_SUB1})
    {
      TowerJetInput *in = new TowerJetInput(src, prefix);
      if (HIJETS::do_vertex_type)
      {
        in->set_GlobalVertexType(HIJETS::vertex_type);
      }
      towerjetreco->add_input(in);
    }
    for (const float radius : radii)
    {
      towerjetreco->add_algo(HIJETS::GetFJAlgo(radius), std::format("{}_Tower_r0{}_{}", HIJETS::algo_prefix, std::lround(10 * radius), name));
    }
    towerjetreco->set_algo_node(HIJETS::jet_node);
    towerjetreco->set_input_node("TOWER");
    towerjetreco->Verbosity(verbosity);
    se->registerSubsystem(towerjetreco);
  };

  bool flow = (HIJETS::rho_sub_flow != 0);
  // do_flow = 3 or the flow variant in mode 3 registered it already
  const bool have_eventplane = HIJETS::do_flow == 3 || (HIJETS::do_flow_variant && HIJETS::flow_variant_mode == 3);
  if (flow && HIJETS::rho_sub_flow == 3 && HIJETS::rho_sub_eventplane_reco && !have_eventplane)
  {
    se->registerSubsystem(new EventPlaneReco("EventPlaneReco_RhoSub"));
  }
  // the event-plane nodes stay as they are, only the rho background is not modulated
  if (HIJETS::rho_sub_flow == 3 && HIJETS::rho_sub_flow_require_calib && !Enable::HIJETS_MC && CDBInterface::instance()->getUrl("SEPD_EventPlaneCalib").empty())
  {
    std::cout << "MakeHIRhoSubTowerJets: WARNING no sEPD event-plane calibration (SEPD_EventPlaneCalib) in the CDB for this run: "
              << "NO flow modulation of the rho background (HIJETS::rho_sub_flow_require_calib)" << std::endl;
    flow = false;
  }

  add_rho(pass1, false);
  if (second_pass)
  {
    // pass 1 finds the jets whose towers the second rho leaves out
    add_sub(pass1, "RhoSubPass1", HIJETS::rho_sub_prefix + "PASS1", {0.2F}, flow && HIJETS::rho_sub_flow_pass1);
    add_rho("", true);
  }
  add_sub("", "RhoSub", HIJETS::rho_sub_prefix, {0.2F, 0.3F, 0.4F, 0.5F}, flow);

  return;
}

// ----------------------------------------------------------------------------
//! Make jets out of tracks with background subtraction
// ----------------------------------------------------------------------------
void MakeHITrackJets()
{
  // set verbosity
  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);

  //---------------
  // Fun4All server
  //---------------
  Fun4AllServer *se = Fun4AllServer::instance();

  // emit warning: background sub will be added later
  std::cerr << "WARNING: Background subtraction for track jets is still in development!\n"
            << "  If you want to do jet reco without background subtraction, please\n"
            << "  use NoBkgdSubJetReco()"
            << std::endl;

  // book jet reconstruction routines on tracks
  JetReco *trackjetreco = new JetReco();
  trackjetreco->add_input(new TrackJetInput(Jet::SRC::TRACK));
  trackjetreco->add_algo(HIJETS::GetFJAlgo(0.2), HIJETS::algo_prefix + "_Track_r02");
  trackjetreco->add_algo(HIJETS::GetFJAlgo(0.3), HIJETS::algo_prefix + "_Track_r03");
  trackjetreco->add_algo(HIJETS::GetFJAlgo(0.4), HIJETS::algo_prefix + "_Track_r04");
  trackjetreco->add_algo(HIJETS::GetFJAlgo(0.5), HIJETS::algo_prefix + "_Track_r05");
  trackjetreco->set_algo_node(HIJETS::jet_node);
  trackjetreco->set_input_node("TRACK");
  trackjetreco->Verbosity(verbosity);
  se->registerSubsystem(trackjetreco);

  // exit back to HIJetReco()
  return;
}

// ----------------------------------------------------------------------------
//! Make jets out of particle-flow elements with background subtraction
// ----------------------------------------------------------------------------
void MakeHIPFlowJets()
{
  // set verbosity
  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);

  //---------------
  // Fun4All server
  //---------------
  Fun4AllServer *se = Fun4AllServer::instance();

  // emit warning: background sub will be added later
  std::cerr << "WARNING: Background subtraction for particle-flow jets is still in development!\n"
            << "  If you want to do jet reco without background subtraction, please\n"
            << "  use NoBkgdSubJetReco.C"
            << std::endl;

  // book jet reconstruction routines on pflow elements
  JetReco *pflowjetreco = new JetReco();
  pflowjetreco->add_input(new ParticleFlowJetInput());
  pflowjetreco->add_algo(HIJETS::GetFJAlgo(0.2), HIJETS::algo_prefix + "_ParticleFlow_r02");
  pflowjetreco->add_algo(HIJETS::GetFJAlgo(0.3), HIJETS::algo_prefix + "_ParticleFlow_r03");
  pflowjetreco->add_algo(HIJETS::GetFJAlgo(0.4), HIJETS::algo_prefix + "_ParticleFlow_r04");
  pflowjetreco->add_algo(HIJETS::GetFJAlgo(0.5), HIJETS::algo_prefix + "_ParticleFlow_r05");
  pflowjetreco->set_algo_node(HIJETS::jet_node);
  pflowjetreco->set_input_node("ELEMENT");
  pflowjetreco->Verbosity(verbosity);
  se->registerSubsystem(pflowjetreco);

  // exit back to HIJetReco()
  return;
}

// ----------------------------------------------------------------------------
//! Run background-subtracted jet reconstruction
// ----------------------------------------------------------------------------
void HIJetReco()
{
  // if simulation, make appropriate truth jets
  if (Enable::HIJETS_MC && Enable::HIJETS_TRUTH) MakeHITruthJets();

  // run approriate jet reconstruction routines
  if (Enable::HIJETS_TOWER) MakeHITowerJets();
  if (Enable::HIJETS_TOWER && HIJETS::do_flow_variant) MakeHIFlowVariantTowerJets();
  if (Enable::HIJETS_TOWER && HIJETS::do_raw_jets) MakeHIRawTowerJets();
  if (Enable::HIJETS_TOWER && HIJETS::do_rho_sub) MakeHIRhoSubTowerJets();
  if (Enable::HIJETS_TRACK) MakeHITrackJets();
  if (Enable::HIJETS_PFLOW) MakeHIPFlowJets();
}

// ----------------------------------------------------------------------------
//! Determine rho from tower input to jet reco (necessary for jet QA)
// ----------------------------------------------------------------------------
void DoRhoCalculation()
{
  // set verbosity
  //  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);

  //---------------
  // Fun4All server
  //---------------
  Fun4AllServer *se = Fun4AllServer::instance();

  // run rho calculations w/ towers
  if (Enable::HIJETS_TOWER)
  {
    // module default estimator: SIGNED_SUM; set_estimator(DetermineTowerRho::Estimator::VECTOR_PT) gives the
    // rho of releases before the rho UE subtraction
    DetermineTowerRho *towRhoCalc = new DetermineTowerRho();
    towRhoCalc->add_method(TowerRho::Method::AREA);
    towRhoCalc->add_method(TowerRho::Method::MULT);
    TowerJetInput *rho_incemc = new TowerJetInput(Jet::CEMC_TOWERINFO_RETOWER, HIJETS::tower_prefix);
    TowerJetInput *rho_inihcal = new TowerJetInput(Jet::HCALIN_TOWERINFO, HIJETS::tower_prefix);
    TowerJetInput *rho_inohcal = new TowerJetInput(Jet::HCALOUT_TOWERINFO, HIJETS::tower_prefix);
    if (HIJETS::do_vertex_type)
    {
      rho_incemc->set_GlobalVertexType(HIJETS::vertex_type);
      rho_inihcal->set_GlobalVertexType(HIJETS::vertex_type);
      rho_inohcal->set_GlobalVertexType(HIJETS::vertex_type);
    }
    towRhoCalc->add_tower_input(rho_incemc);
    towRhoCalc->add_tower_input(rho_inihcal);
    towRhoCalc->add_tower_input(rho_inohcal);
    se->registerSubsystem(towRhoCalc);
  }

  // run rho calculations w/ tracks
  if (Enable::HIJETS_TRACK)
  {
    DetermineEventRho *trkRhoCalc = new DetermineEventRho();
    trkRhoCalc->add_method(EventRho::Method::AREA, "EventRho_AREA");
    trkRhoCalc->add_method(EventRho::Method::MULT, "EventRho_MULT");
    trkRhoCalc->add_input(new TrackJetInput(Jet::SRC::TRACK));
    se->registerSubsystem(trkRhoCalc);
  }

  // exit back to main macro
  return;
}

#endif
