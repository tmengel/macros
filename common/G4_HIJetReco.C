#ifndef MACRO_G4HIJETRECO_C
#define MACRO_G4HIJETRECO_C

#include <GlobalVariables.C>

#include <jetbase/FastJetAlgo.h>
#include <jetbase/JetReco.h>
#include <jetbase/TowerJetInput.h>
#include <g4jets/TruthJetInput.h>

#include <jetbackground/CopyAndSubtractJets.h>
#include <jetbackground/DetermineTowerBackground.h>
#include <jetbackground/DetermineTowerRho.h>
#include <jetbackground/FastJetAlgoSub.h>
#include <jetbackground/RetowerCEMC.h>
#include <jetbackground/SubtractTowers.h>
#include <jetbackground/SubtractTowersCS.h>
#include <jetbackground/TowerRho.h>
#include <jetbackground/TowerRhoToBackground.h>
#include <jetbackground/TowerRhov1.h>

#include <eventplaneinfo/Eventplaneinfo.h>
#include <eventplaneinfo/EventPlaneReco.h>

#include <fun4all/Fun4AllServer.h>

#include <cmath>
#include <format>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

R__LOAD_LIBRARY(libjetbase.so)
R__LOAD_LIBRARY(libg4jets.so)
R__LOAD_LIBRARY(libjetbackground.so)
R__LOAD_LIBRARY(libeventplaneinfo.so)

namespace Enable
{
  bool HIJETS = false;
  int HIJETS_VERBOSITY = 0;
}  // namespace Enable

namespace G4HIJETS
{
  // do_flow = 0 --noflow
  // do_flow = 1 --psi2 derived from calo
  // do_flow = 2 --psi2 derived from HIJING
  // do_flow = 3 --psi2 derived from sEPD
  int do_flow = 0;
  bool do_CS = false;

  // also make jets from rho-subtracted towers:
  //   DetermineTowerRho (one per layer) -> TowerRhoToBackground -> SubtractTowers
  // subtracted towers go to <rho_sub_prefix>_*_SUB1, jets to AntiKt_Tower_r0X_RhoSub
  bool do_rho_sub = false;
  TowerRho::Method rho_sub_method = TowerRho::Method::MULT;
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

  ///! seed jet acceptance of the per-layer rho: < 0 = the tower eta range shrunk by R
  ///! (default), else |eta_jet| < value (the calibration must be made with the same setting)
  float rho_sub_seed_abs_eta = -1;

  ///! second rho pass, on by default (MULT method only; off for any other): the chain runs once
  ///! (pass 1, own nodes: rho TowerRho_<layer>_<method>_Pass1, background
  ///! TowerInfoBackground_RhoSubPass1, towers <rho_sub_prefix>PASS1_..._SUB1, R = 0.2 jets
  ///! AntiKt_Tower_r02_RhoSubPass1). A second DetermineTowerRho per layer then takes the
  ///! background jets of pass 1 without the towers within rho_sub_exclusion_dr of a pass-1 R = 0.2
  ///! jet above rho_sub_exclusion_pt, chooses the hardest again and gives the rho that is
  ///! subtracted from all towers (nodes as without the second pass). Both passes use the same
  ///! eta-shape payload, which must be derived with the second pass on (step "ue2" of the rho UE
  ///! calibration)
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
  // v2 from the unsubtracted towers without those near the pass-1 jets; no modulation for an event
  // without a plane; pass 1 unmodulated unless rho_sub_flow_pass1; EventPlaneReco registered for
  // mode 3 unless rho_sub_eventplane_reco = false or do_flow = 3 made it
  int rho_sub_flow = 0;
  bool rho_sub_flow_pass1 = false;
  ///! towers left out of the v2 fit: pT threshold and dR of the pass-1 R = 0.2 jets, < 0 = rho_sub_exclusion_pt / _dr
  ///! (default). These four change neither rho nor its payloads (unless rho_sub_flow_pass1 is on)
  float rho_sub_flow_exclusion_pt = -1;
  float rho_sub_flow_exclusion_dr = -1;
  ///! v2 fit: partly dead retowered EMCal towers enter with their live area, as ue_live_fraction subtracts them (default off: as full towers)
  bool rho_sub_flow_live_area = false;
  ///! no modulation above this centrality in percent (needs CentralityInfo; without it no modulation); < 0 = no limit (default)
  int rho_sub_flow_max_centrality = -1;
  bool rho_sub_eventplane_reco = true;
}  // namespace G4HIJETS

void HIJetReco()
{

  int verbosity = std::max(Enable::VERBOSITY, Enable::HIJETS_VERBOSITY);

  //---------------
  // Fun4All server
  //---------------

  Fun4AllServer *se = Fun4AllServer::instance();

  JetReco *truthjetreco = new JetReco();
  TruthJetInput *tji = new TruthJetInput(Jet::PARTICLE);
  tji->add_embedding_flag(0);  // changes depending on signal vs. embedded
  truthjetreco->add_input(tji);
  truthjetreco->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.2), "AntiKt_Truth_r02");
  truthjetreco->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.3), "AntiKt_Truth_r03");
  truthjetreco->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.4), "AntiKt_Truth_r04");
  truthjetreco->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.5), "AntiKt_Truth_r05");
  truthjetreco->set_algo_node("ANTIKT");
  truthjetreco->set_input_node("TRUTH");
  truthjetreco->Verbosity(verbosity);
  se->registerSubsystem(truthjetreco);

  if(G4HIJETS::do_flow == 3)
  {
      EventPlaneReco *epreco = new EventPlaneReco();
      se->registerSubsystem(epreco);
  }



  RetowerCEMC *rcemc = new RetowerCEMC(); 
  rcemc->Verbosity(verbosity); 
  rcemc->set_towerinfo(true);
  se->registerSubsystem(rcemc); 

  JetReco *towerjetreco = new JetReco();
  towerjetreco->add_input(new TowerJetInput(Jet::CEMC_TOWERINFO_RETOWER));
  towerjetreco->add_input(new TowerJetInput(Jet::HCALIN_TOWERINFO));
  towerjetreco->add_input(new TowerJetInput(Jet::HCALOUT_TOWERINFO));
  towerjetreco->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.2), "AntiKt_TowerInfo_HIRecoSeedsRaw_r02");
  towerjetreco->set_algo_node("ANTIKT");
  towerjetreco->set_input_node("TOWER");
  towerjetreco->Verbosity(verbosity); 
  se->registerSubsystem(towerjetreco);

 DetermineTowerBackground *dtb = new DetermineTowerBackground();
  dtb->SetBackgroundOutputName("TowerInfoBackground_Sub1");
  dtb->SetFlow(G4HIJETS::do_flow);
  dtb->SetSeedType(0);
  dtb->SetSeedJetD(3);
  // dtb->set_towerinfo(true);
  dtb->Verbosity(verbosity); 
  se->registerSubsystem(dtb);


  CopyAndSubtractJets *casj = new CopyAndSubtractJets();
  casj->set_ue_live_fraction(G4HIJETS::ue_live_fraction);
  casj->SetFlowModulation(G4HIJETS::do_flow);
  casj->Verbosity(verbosity); 
  se->registerSubsystem(casj);
  

  DetermineTowerBackground *dtb2 = new DetermineTowerBackground();
  dtb2->SetBackgroundOutputName("TowerInfoBackground_Sub2");
  dtb2->SetFlow(G4HIJETS::do_flow);
  dtb2->SetSeedType(1);
  dtb2->SetSeedJetPt(7);
  dtb2->Verbosity(verbosity); 
  // dtb2->set_towerinfo(true);
  se->registerSubsystem(dtb2);
  

  SubtractTowers *st = new SubtractTowers();
  st->set_ue_live_fraction(G4HIJETS::ue_live_fraction);
  st->SetFlowModulation(G4HIJETS::do_flow);
  st->Verbosity(verbosity);
  se->registerSubsystem(st);

  towerjetreco = new JetReco();
  towerjetreco->add_input(new TowerJetInput(Jet::CEMC_TOWERINFO_SUB1));
  towerjetreco->add_input(new TowerJetInput(Jet::HCALIN_TOWERINFO_SUB1));
  towerjetreco->add_input(new TowerJetInput(Jet::HCALOUT_TOWERINFO_SUB1));
  towerjetreco->add_algo(new FastJetAlgoSub(Jet::ANTIKT, 0.2, verbosity), "AntiKt_Tower_r02_Sub1");
  towerjetreco->add_algo(new FastJetAlgoSub(Jet::ANTIKT, 0.3, verbosity), "AntiKt_Tower_r03_Sub1");
  towerjetreco->add_algo(new FastJetAlgoSub(Jet::ANTIKT, 0.4, verbosity), "AntiKt_Tower_r04_Sub1");
  towerjetreco->add_algo(new FastJetAlgoSub(Jet::ANTIKT, 0.5, verbosity), "AntiKt_Tower_r05_Sub1");
  towerjetreco->set_algo_node("ANTIKT");
  towerjetreco->set_input_node("TOWER");
  towerjetreco->Verbosity(verbosity);
  se->registerSubsystem(towerjetreco);

  if (G4HIJETS::do_rho_sub)
  {
    const std::string method = TowerRhov1::get_method_string(G4HIJETS::rho_sub_method);
    const std::vector<std::pair<Jet::SRC, std::string>> layers = {
        {Jet::CEMC_TOWERINFO_RETOWER, "CEMC"},
        {Jet::HCALIN_TOWERINFO, "HCALIN"},
        {Jet::HCALOUT_TOWERINFO, "HCALOUT"}};
    // the second pass removes towers from the background jets: multiplicity method only
    bool second_pass = G4HIJETS::rho_sub_second_pass;
    if (second_pass && G4HIJETS::rho_sub_method != TowerRho::Method::MULT)
    {
      std::cout << "HIJetReco: the second rho pass needs the MULT method, running one pass" << std::endl;
      second_pass = false;
    }
    const std::string pass1 = second_pass ? "_Pass1" : "";
    const std::string excl_jets = "AntiKt_Tower_r02_RhoSubPass1";

    // rho per layer -> TowerRho_<layer>_<method><tag> (background jets in <rho node>_SeedJets);
    // exclude: the second pass, on the background jets of pass 1
    auto add_rho = [&](const std::string &tag, const bool exclude)
    {
      for (const auto &[src, layer] : layers)
      {
        DetermineTowerRho *rhoCalc = new DetermineTowerRho(std::format("DetermineTowerRho{}_{}", tag, layer));
        // the estimator of the rho UE subtraction (signed sum, background jets written), also the module default
        rhoCalc->set_estimator(DetermineTowerRho::Estimator::SIGNED_SUM);
        rhoCalc->add_method(G4HIJETS::rho_sub_method, std::format("TowerRho_{}_{}{}", layer, method, tag));
        rhoCalc->add_input(new TowerJetInput(src));
        // tower shape map for the seed jets, and the seed acceptance
        if (G4HIJETS::rho_sub_tower_shape)
        {
          if (!G4HIJETS::rho_sub_tower_shape_path.empty())
          {
            rhoCalc->set_tower_shape_path(G4HIJETS::rho_sub_tower_shape_path);
          }
          else
          {
            rhoCalc->set_tower_shape_cdb_tag(G4HIJETS::rho_sub_tower_shape_tag);
          }
          if (!G4HIJETS::rho_sub_knee_path.empty())
          {
            rhoCalc->set_mbd_knee_path(G4HIJETS::rho_sub_knee_path);
          }
          else if (G4HIJETS::rho_sub_tower_shape_path.empty())
          {
            rhoCalc->set_mbd_knee_cdb_tag(G4HIJETS::rho_sub_knee_tag);
          }
        }
        if (G4HIJETS::rho_sub_seed_abs_eta >= 0)
        {
          rhoCalc->set_jet_abs_eta(G4HIJETS::rho_sub_seed_abs_eta);
        }
        if (exclude)
        {
          rhoCalc->set_exclusion_jets(excl_jets, G4HIJETS::rho_sub_exclusion_pt, G4HIJETS::rho_sub_exclusion_dr);
          if (G4HIJETS::rho_sub_reuse_jets)
          {
            rhoCalc->set_background_jets(std::format("TowerRho_{}_{}{}_SeedJets", layer, method, pass1));
          }
        }
        rhoCalc->Verbosity(verbosity);
        se->registerSubsystem(rhoCalc);
      }
    };

    // the three rho values of <tag> -> TowerBackground -> subtracted towers <prefix>_..._SUB1 ->
    // jets AntiKt_Tower_r0X_<name>
    auto add_sub = [&](const std::string &tag, const std::string &name, const std::string &prefix, const std::vector<float> &radii, const bool flow)
    {
      TowerRhoToBackground *rho2bkg = new TowerRhoToBackground("TowerRhoToBackground_" + name);
      rho2bkg->set_emcal_rho_node("TowerRho_CEMC_" + method + tag);
      rho2bkg->set_ihcal_rho_node("TowerRho_HCALIN_" + method + tag);
      rho2bkg->set_ohcal_rho_node("TowerRho_HCALOUT_" + method + tag);
      rho2bkg->set_background_node("TowerInfoBackground_" + name);
      // UE model: calibrated (affine or multiplicative) from the payload, or uncalibrated
      if (G4HIJETS::rho_sub_model != G4HIJETS::RhoSubModel::NONE)
      {
        if (!G4HIJETS::rho_sub_eta_calib_path.empty())
        {
          rho2bkg->set_eta_calib_path(G4HIJETS::rho_sub_eta_calib_path);
        }
        else
        {
          rho2bkg->set_eta_calib_cdb_tag(G4HIJETS::rho_sub_eta_calib_tag);
        }
        if (!G4HIJETS::rho_sub_knee_path.empty())
        {
          rho2bkg->set_mbd_knee_path(G4HIJETS::rho_sub_knee_path);
        }
        else if (G4HIJETS::rho_sub_eta_calib_path.empty())
        {
          rho2bkg->set_mbd_knee_cdb_tag(G4HIJETS::rho_sub_knee_tag);
        }
        if (tag.empty())  // pass 1 reads the same payload: one check
        {
          rho2bkg->set_rho_passes(second_pass ? 2 : 1);
        }
        rho2bkg->set_calib_model(G4HIJETS::rho_sub_model == G4HIJETS::RhoSubModel::AFFINE ? TowerRhoToBackground::CalibModel::AFFINE : TowerRhoToBackground::CalibModel::MULTIPLICATIVE);
      }
      if (flow)
      {
        rho2bkg->set_flow(G4HIJETS::rho_sub_flow);
        if (second_pass && tag.empty())
        {
          rho2bkg->add_flow_exclusion_jets(excl_jets,
                                           G4HIJETS::rho_sub_flow_exclusion_pt < 0 ? G4HIJETS::rho_sub_exclusion_pt : G4HIJETS::rho_sub_flow_exclusion_pt,
                                           G4HIJETS::rho_sub_flow_exclusion_dr < 0 ? G4HIJETS::rho_sub_exclusion_dr : G4HIJETS::rho_sub_flow_exclusion_dr);
        }
        rho2bkg->set_flow_live_area(G4HIJETS::rho_sub_flow_live_area);
        rho2bkg->set_flow_max_centrality(G4HIJETS::rho_sub_flow_max_centrality);
      }
      rho2bkg->Verbosity(verbosity);
      se->registerSubsystem(rho2bkg);

      SubtractTowers *strho = new SubtractTowers("SubtractTowers_" + name);
      strho->SetFlowModulation(flow);
      strho->set_ue_live_fraction(G4HIJETS::ue_live_fraction);
      strho->set_inputTowerBackgroundNode("TowerInfoBackground_" + name);
      strho->set_emcal_output_node(prefix + "_CEMC_RETOWER_SUB1");
      strho->set_ihcal_output_node(prefix + "_HCALIN_SUB1");
      strho->set_ohcal_output_node(prefix + "_HCALOUT_SUB1");
      strho->Verbosity(verbosity);
      se->registerSubsystem(strho);

      JetReco *towerjetrecoRho = new JetReco("TowerJetReco_" + name);
      towerjetrecoRho->add_input(new TowerJetInput(Jet::CEMC_TOWERINFO_SUB1, prefix));
      towerjetrecoRho->add_input(new TowerJetInput(Jet::HCALIN_TOWERINFO_SUB1, prefix));
      towerjetrecoRho->add_input(new TowerJetInput(Jet::HCALOUT_TOWERINFO_SUB1, prefix));
      for (const float radius : radii)
      {
        towerjetrecoRho->add_algo(new FastJetAlgoSub(Jet::ANTIKT, radius, verbosity), "AntiKt_Tower_r0" + std::to_string(static_cast<int>(std::lround(10 * radius))) + "_" + name);
      }
      towerjetrecoRho->set_algo_node("ANTIKT");
      towerjetrecoRho->set_input_node("TOWER");
      towerjetrecoRho->Verbosity(verbosity);
      se->registerSubsystem(towerjetrecoRho);
    };

    const bool flow = (G4HIJETS::rho_sub_flow != 0);
    if (flow && G4HIJETS::rho_sub_flow == 3 && G4HIJETS::rho_sub_eventplane_reco && G4HIJETS::do_flow != 3)  // do_flow = 3 registered it already
    {
      se->registerSubsystem(new EventPlaneReco("EventPlaneReco_RhoSub"));
    }

    add_rho(pass1, false);
    if (second_pass)
    {
      // pass 1 finds the jets whose towers the second rho leaves out
      add_sub(pass1, "RhoSubPass1", G4HIJETS::rho_sub_prefix + "PASS1", {0.2F}, flow && G4HIJETS::rho_sub_flow_pass1);
      add_rho("", true);
    }
    add_sub("", "RhoSub", G4HIJETS::rho_sub_prefix, {0.2F, 0.3F, 0.4F, 0.5F}, flow);
  }

  if (G4HIJETS::do_CS)
  {
    SubtractTowersCS *stCS = new SubtractTowersCS();
    stCS->SetFlowModulation(G4HIJETS::do_flow);
    stCS->SetAlpha(1);
    stCS->SetDeltaRmax(0.3);
    stCS->Verbosity(verbosity);
    se->registerSubsystem(stCS);

    JetReco *towerjetrecoCS = new JetReco();
    towerjetrecoCS->add_input(new TowerJetInput(Jet::CEMC_TOWER_SUB1CS));
    towerjetrecoCS->add_input(new TowerJetInput(Jet::HCALIN_TOWER_SUB1CS));
    towerjetrecoCS->add_input(new TowerJetInput(Jet::HCALOUT_TOWER_SUB1CS));
    // note that CS can use the regular FastJetAlgo without extra modifications for negative-E inputs
    towerjetrecoCS->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.2, verbosity), "AntiKt_Tower_r02_Sub1CS");
    towerjetrecoCS->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.3, verbosity), "AntiKt_Tower_r03_Sub1CS");
    towerjetrecoCS->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.4, verbosity), "AntiKt_Tower_r04_Sub1CS");
    towerjetrecoCS->add_algo(new FastJetAlgo(Jet::ANTIKT, 0.5, verbosity), "AntiKt_Tower_r05_Sub1CS");
    towerjetrecoCS->set_algo_node("ANTIKT");
    towerjetrecoCS->set_input_node("TOWER");
    towerjetrecoCS->Verbosity(verbosity);
    se->registerSubsystem(towerjetrecoCS);
  }

  return;
}
#endif
