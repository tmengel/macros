#ifndef RHOUECALIBRHO_C
#define RHOUECALIBRHO_C

// The rho estimate of the "ue" and "ue2" steps of Fun4All_RhoUECalib.C and Fun4All_RhoUECalib_Sim.C,
// exactly as HIJetReco.C runs it (MULT, 2 hardest background jets omitted): rho per layer in the nodes
// TowerRho_<layer>_MULT that RhoUECalibMaker reads.
//   pass1_ue_payload empty ("ue"): one DetermineTowerRho per layer.
//   pass1_ue_payload set ("ue2"): the second pass of HIJetReco.C (HIJETS::rho_sub_second_pass). Pass 1
//     (rho per layer -> TowerRhoToBackground with pass1_ue_payload -> SubtractTowers -> anti-kT R = 0.2
//     jets), then a second DetermineTowerRho per layer on the background jets of pass 1 without the towers
//     within exclusion_dr of an R = 0.2 jet above exclusion_pt. The payload made from this step converts
//     that second rho into the UE; it is the one to use with the second pass, in both passes.

#include <fun4all/Fun4AllServer.h>

#include <globalvertex/GlobalVertex.h>

#include <jetbackground/DetermineTowerRho.h>
#include <jetbackground/FastJetAlgoSub.h>
#include <jetbackground/SubtractTowers.h>
#include <jetbackground/TowerRho.h>
#include <jetbackground/TowerRhoToBackground.h>

#include <jetbase/FastJetOptions.h>
#include <jetbase/Jet.h>
#include <jetbase/JetReco.h>
#include <jetbase/TowerJetInput.h>

#include <format>
#include <string>
#include <utility>
#include <vector>

R__LOAD_LIBRARY(libjetbase.so)
R__LOAD_LIBRARY(libjetbackground.so)

void RhoUECalibRho(
    const std::string &tower_prefix,
    const std::string &tower_shape_payload,
    const float seed_abs_eta,
    const std::string &pass1_ue_payload = "",
    const float exclusion_pt = 7.0,
    const float exclusion_dr = 0.4)
{
  auto *se = Fun4AllServer::instance();
  const std::vector<std::pair<Jet::SRC, std::string>> layers = {
      {Jet::CEMC_TOWERINFO_RETOWER, "CEMC"},
      {Jet::HCALIN_TOWERINFO, "HCALIN"},
      {Jet::HCALOUT_TOWERINFO, "HCALOUT"}};
  const bool second_pass = !pass1_ue_payload.empty();
  const std::string tag1 = second_pass ? "_Pass1" : "";
  const std::string excl_jets = "AntiKt_Tower_r02_RhoSubPass1";

  // one DetermineTowerRho per layer; tag "" writes the nodes the maker reads
  auto add_rho = [&](const std::string &tag, const bool exclude)
  {
    for (const auto &[src, layer] : layers)
    {
      auto *rho = new DetermineTowerRho(std::format("DetermineTowerRho{}_{}", tag, layer));
      // the estimator of the rho UE subtraction (signed sum, background jets written), also the module default
      rho->set_estimator(DetermineTowerRho::Estimator::SIGNED_SUM);
      rho->add_method(TowerRho::Method::MULT, std::format("TowerRho_{}_MULT{}", layer, tag));
      auto *in = new TowerJetInput(src, tower_prefix);
      in->set_GlobalVertexType(GlobalVertex::MBD);
      rho->add_input(in);
      if (seed_abs_eta >= 0)
      {
        rho->set_jet_abs_eta(seed_abs_eta);
      }
      if (!tower_shape_payload.empty())
      {
        rho->set_tower_shape_path(tower_shape_payload);
        rho->set_vertex_type(GlobalVertex::MBD);
      }
      if (exclude)
      {
        rho->set_exclusion_jets(excl_jets, exclusion_pt, exclusion_dr);
        rho->set_background_jets(std::format("TowerRho_{}_MULT{}_SeedJets", layer, tag1));
      }
      se->registerSubsystem(rho);
    }
  };

  add_rho(tag1, false);
  if (!second_pass)
  {
    return;
  }

  // pass 1: UE from the first rho, subtraction, R = 0.2 jets
  auto *rho2bkg = new TowerRhoToBackground("TowerRhoToBackground_Pass1");
  rho2bkg->set_emcal_rho_node("TowerRho_CEMC_MULT" + tag1);
  rho2bkg->set_ihcal_rho_node("TowerRho_HCALIN_MULT" + tag1);
  rho2bkg->set_ohcal_rho_node("TowerRho_HCALOUT_MULT" + tag1);
  rho2bkg->set_background_node("TowerInfoBackground_RhoSubPass1");
  rho2bkg->set_vertex_type(GlobalVertex::MBD);
  rho2bkg->set_eta_calib_path(pass1_ue_payload);
  rho2bkg->set_calib_model(TowerRhoToBackground::CalibModel::AFFINE);
  se->registerSubsystem(rho2bkg);

  const std::string prefix1 = "TOWERINFO_RHOSUBPASS1";
  auto *st = new SubtractTowers("SubtractTowers_RhoSubPass1");
  st->set_ue_live_fraction(true);
  st->set_towerNodePrefix(tower_prefix);
  st->set_inputTowerBackgroundNode("TowerInfoBackground_RhoSubPass1");
  st->set_emcal_output_node(prefix1 + "_CEMC_RETOWER_SUB1");
  st->set_ihcal_output_node(prefix1 + "_HCALIN_SUB1");
  st->set_ohcal_output_node(prefix1 + "_HCALOUT_SUB1");
  se->registerSubsystem(st);

  auto *jetreco = new JetReco("TowerJetReco_RhoSubPass1");
  for (const auto src : {Jet::CEMC_TOWERINFO_SUB1, Jet::HCALIN_TOWERINFO_SUB1, Jet::HCALOUT_TOWERINFO_SUB1})
  {
    auto *in = new TowerJetInput(src, prefix1);
    in->set_GlobalVertexType(GlobalVertex::MBD);
    jetreco->add_input(in);
  }
  jetreco->add_algo(new FastJetAlgoSub(FastJetOptions({Jet::ANTIKT, JET_R, 0.2F})), excl_jets);
  jetreco->set_algo_node("ANTIKT");
  jetreco->set_input_node("TOWER");
  se->registerSubsystem(jetreco);

  // second pass: the background jets of pass 1 without the towers near those jets
  add_rho("", true);
}

#endif
