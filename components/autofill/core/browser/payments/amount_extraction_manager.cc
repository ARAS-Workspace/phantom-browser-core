// Copyright 2025 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/autofill/core/browser/payments/amount_extraction_manager.h"

#include <stdint.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/check.h"
#include "base/check_deref.h"
#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "base/location.h"
#include "base/logging.h"
#include "base/numerics/checked_math.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "build/buildflag.h"
#include "components/autofill/core/browser/field_types.h"
#include "components/autofill/core/browser/filling/filling_product.h"
#include "components/autofill/core/browser/foundations/autofill_driver.h"
#include "components/autofill/core/browser/foundations/browser_autofill_manager.h"
#include "components/autofill/core/browser/metrics/payments/amount_extraction_metrics.h"
#include "components/autofill/core/browser/payments/amount_extraction_heuristic_regexes.h"
#include "components/autofill/core/browser/payments/bnpl_util.h"
#include "components/autofill/core/browser/payments/constants.h"
#include "components/autofill/core/browser/suggestions/suggestion.h"
#include "components/autofill/core/browser/suggestions/suggestion_type.h"
#include "components/autofill/core/common/autofill_payments_features.h"
#include "components/autofill/core/common/dense_set.h"
#include "third_party/re2/src/re2/re2.h"

namespace autofill::payments {

AmountExtractionManager::AmountExtractionManager(
    BrowserAutofillManager* autofill_manager)
    : autofill_manager_(CHECK_DEREF(autofill_manager)) {}

AmountExtractionManager::~AmountExtractionManager() = default;

// static
std::optional<int64_t>
AmountExtractionManager::MaybeParseAmountToMonetaryMicroUnits(
    const std::string& amount) {
  const RE2 re(
      R"([^0-9,eE\-]*(0|[0-9]{1,3}(,?[0-9]{3})*)(\.([0-9]{2}))[^0-9eE\-]*)");
  std::string dollar;
  std::string cent;
  // The first regex capture group gives dollar and the fourth gives the cent.
  if (!RE2::FullMatch(amount, re, &dollar, nullptr, nullptr, &cent)) {
    return std::nullopt;
  }
  std::erase(dollar, ',');

  int64_t dollar_value = 0;
  int64_t cent_value = 0;
  base::StringToInt64(dollar, &dollar_value);
  base::StringToInt64(cent, &cent_value);

  // Safely multiply to convert amount to micro.
  int64_t micro_amount = 0;
  base::CheckedNumeric<int64_t> checked_dollar_value =
      base::CheckedNumeric<int64_t>(dollar_value) * kMicrosPerDollar;
  base::CheckedNumeric<int64_t> checked_cent_value =
      base::CheckedNumeric<int64_t>(cent_value) * (kMicrosPerDollar / 100);
  base::CheckedNumeric<int64_t> checked_result =
      checked_dollar_value + checked_cent_value;
  if (!checked_result.AssignIfValid(&micro_amount)) {
    return std::nullopt;
  }
  return micro_amount;
}

DenseSet<AmountExtractionManager::EligibleFeature>
AmountExtractionManager::GetEligibleFeatures(
    bool is_autofill_payments_enabled,
    bool should_suppress_suggestions,
    const std::vector<Suggestion>& suggestions,
    FillingProduct filling_product,
    FieldType field_type) const {
  if (ShouldShowBnplSuggestions(autofill_manager_->client(), field_type) &&
      filling_product == FillingProduct::kCreditCard &&
      base::FeatureList::IsEnabled(
          features::kAutofillEnablePayNowPayLaterTabs)) {
    // In the Pay Now Pay Later tabs case, if there is no BNPL suggestion and no
    // loading throbber suggestion, then no pay later tab was displayed, so
    // return that there are no eligible features.
    if (std::ranges::none_of(suggestions, [](const Suggestion& suggestion) {
          return (suggestion.type == SuggestionType::kBnplEntry ||
                  suggestion.type == SuggestionType::kLoadingThrobber);
        })) {
      return {};
    }
  } else {
    // If there is an ongoing search, do not trigger the search.
    if (search_request_pending_) {
      return {};
    }
    // If autofill is not available, do not trigger the search.
    if (!is_autofill_payments_enabled) {
      return {};
    }

    // If the interacted form field is CVC, do not trigger the search.
    if (kCvcFieldTypes.find(field_type) != kCvcFieldTypes.end()) {
      return {};
    }

    // If there are no suggestions, do not trigger the search as suggestions
    // showing is a requirement for amount extraction.
    if (suggestions.empty()) {
      return {};
    }
    // If there are no suggestions, do not trigger the search as suggestions
    // showing is a requirement for amount extraction.
    if (should_suppress_suggestions) {
      return {};
    }
    // Amount extraction is only offered for Credit Card filling scenarios.
    if (filling_product != FillingProduct::kCreditCard) {
      return {};
    }
  }

  const DenseSet<EligibleFeature> eligible_features =
      CheckEligibilityForFeaturesRequiringAmountExtraction();

  // Run after all other feature eligibilities are checked to only check feature
  // flag for eligible users.
  if (!eligible_features.empty() &&
      base::FeatureList::IsEnabled(features::kAutofillEnableAmountExtraction)) {
    return eligible_features;
  }

  return {};
}

void AmountExtractionManager::TriggerCheckoutAmountExtraction(
    AmountExtractionCallback callback) {
  if (search_request_pending_) {
    return;
  }
  auto [result_callback, on_timeout_reached_callback] =
      base::SplitOnceCallback(std::move(callback));
  search_request_pending_ = true;
  const AmountExtractionHeuristicRegexes& heuristics =
      AmountExtractionHeuristicRegexes::GetInstance();
  GetMainFrameDriver()->ExtractLabeledTextNodeValue(
      base::UTF8ToUTF16(heuristics.amount_pattern()),
      base::UTF8ToUTF16(heuristics.keyword_pattern()),
      heuristics.number_of_ancestor_levels_to_search(),
      base::BindOnce(&AmountExtractionManager::OnCheckoutAmountReceived,
                     weak_ptr_factory_.GetWeakPtr(), base::TimeTicks::Now(),
                     std::move(result_callback)));

  base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE,
      base::BindOnce(&AmountExtractionManager::OnTimeoutReached,
                     weak_ptr_factory_.GetWeakPtr(),
                     std::move(on_timeout_reached_callback)),
      kAmountExtractionWaitTime);
}

bool AmountExtractionManager::HasTimedOutForPageLoad() const {
  return amount_extraction_status_.has_timed_out_for_page_load;
}

bool AmountExtractionManager::SeenUnsupportedCurrencyForPageLoad() const {
  return amount_extraction_status_.seen_unsupported_currency_for_page_load;
}

void AmountExtractionManager::OnCheckoutAmountReceived(
    base::TimeTicks search_request_start_timestamp,
    AmountExtractionCallback result_callback,
    const std::string& extracted_amount) {
  base::TimeDelta latency =
      base::TimeTicks::Now() - search_request_start_timestamp;
  autofill_metrics::AmountExtractionResult result =
      extracted_amount.empty()
          ? autofill_metrics::AmountExtractionResult::kAmountNotFound
          : autofill_metrics::AmountExtractionResult::kSuccessful;
  if (!has_logged_amount_extraction_result_) {
    autofill_metrics::LogAmountExtractionResult(
        latency, result, GetMainFrameDriver()->GetPageUkmSourceId());
    has_logged_amount_extraction_result_ = true;
  }

  std::optional<int64_t> parsed_extracted_amount =
      MaybeParseAmountToMonetaryMicroUnits(extracted_amount);

  std::move(result_callback)
      .Run(parsed_extracted_amount,
           /*timeout_reached=*/false);
  if constexpr (BUILDFLAG(IS_MAC) || BUILDFLAG(IS_LINUX)) {
    if (base::FeatureList::IsEnabled(
            features::kAutofillEnableAmountExtractionTesting)) {
      VLOG(3) << "The result of amount extraction on domain "
              << autofill_manager_->client()
                     .GetLastCommittedPrimaryMainFrameOrigin()
              << " is " << extracted_amount << " with latency of "
              << latency.InMilliseconds() << " milliseconds.";
    }
  }

  Reset();
}

void AmountExtractionManager::OnTimeoutReached(
    AmountExtractionCallback callback) {
  amount_extraction_status_.has_timed_out_for_page_load = true;
  // Once timeout is reached, cancel all the pending function calls.
  weak_ptr_factory_.InvalidateWeakPtrs();

  // If the amount is found, ignore this callback.
  if (!search_request_pending_) {
    return;
  }
  search_request_pending_ = false;
  std::move(callback).Run(
      /*extracted_amount=*/std::nullopt,
      /*timeout_reached=*/true);
  if (!has_logged_amount_extraction_result_) {
    autofill_metrics::LogAmountExtractionResult(
        /*latency=*/std::nullopt,
        autofill_metrics::AmountExtractionResult::kTimeout,
        GetMainFrameDriver()->GetPageUkmSourceId());
    has_logged_amount_extraction_result_ = true;
  }

  if constexpr (BUILDFLAG(IS_MAC) || BUILDFLAG(IS_LINUX)) {
    if (base::FeatureList::IsEnabled(
            features::kAutofillEnableAmountExtractionTesting)) {
      VLOG(3) << "The amount extraction on domain "
              << autofill_manager_->client()
                     .GetLastCommittedPrimaryMainFrameOrigin()
              << " reached a timeout.";
    }
  }

  Reset();
}

DenseSet<AmountExtractionManager::EligibleFeature>
AmountExtractionManager::CheckEligibilityForFeaturesRequiringAmountExtraction()
    const {
  DenseSet<EligibleFeature> eligible_features;

  // Check eligibility of BNPL feature.
  if constexpr (BUILDFLAG(IS_MAC) || BUILDFLAG(IS_LINUX)) {
    if (IsEligibleForBnpl(autofill_manager_->client())) {
      eligible_features.insert(EligibleFeature::kBnpl);
    }
  }

  return eligible_features;
}

AutofillDriver* AmountExtractionManager::GetMainFrameDriver() {
  AutofillDriver* driver = &autofill_manager_->driver();
  while (driver->GetParent()) {
    driver = driver->GetParent();
  }
  return driver;
}

void AmountExtractionManager::Reset() {
  weak_ptr_factory_.InvalidateWeakPtrs();
  search_request_pending_ = false;
}

}  // namespace autofill::payments
