// Copyright 2025 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/autofill/core/browser/payments/bnpl_util.h"

#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include "base/check.h"
#include "base/check_op.h"
#include "base/containers/span.h"
#include "base/containers/to_vector.h"
#include "base/feature_list.h"
#include "base/notreached.h"
#include "base/rand_util.h"
#include "base/strings/string_number_conversions.h"
#include "base/types/optional_ref.h"
#include "build/buildflag.h"
#include "components/autofill/core/browser/data_manager/payments/payments_data_manager.h"
#include "components/autofill/core/browser/data_model/payments/bnpl_issuer.h"
#include "components/autofill/core/browser/field_types.h"
#include "components/autofill/core/browser/foundations/autofill_client.h"
#include "components/autofill/core/browser/payments/amount_extraction_manager.h"
#include "components/autofill/core/browser/payments/constants.h"
#include "components/autofill/core/browser/payments/currency_formatter.h"
#include "components/autofill/core/browser/payments/payments_autofill_client.h"
#include "components/autofill/core/browser/suggestions/suggestion.h"
#include "components/autofill/core/common/autofill_payments_features.h"
#include "components/strings/grit/components_strings.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/gfx/range/range.h"

namespace autofill::payments {

BnplIssuerContext::BnplIssuerContext() = default;

BnplIssuerContext::BnplIssuerContext(BnplIssuer issuer,
                                     BnplIssuerEligibilityForPage eligibility)
    : issuer(std::move(issuer)), eligibility(eligibility) {}

BnplIssuerContext::BnplIssuerContext(const BnplIssuerContext& other) = default;

BnplIssuerContext::BnplIssuerContext(BnplIssuerContext&&) = default;

BnplIssuerContext& BnplIssuerContext::operator=(
    const BnplIssuerContext& other) = default;

BnplIssuerContext& BnplIssuerContext::operator=(BnplIssuerContext&&) = default;

BnplIssuerContext::~BnplIssuerContext() = default;

bool BnplIssuerContext::operator==(const BnplIssuerContext&) const = default;

bool BnplIssuerContext::IsEligible() const {
  switch (eligibility) {
    case BnplIssuerEligibilityForPage::kUndefined:
      NOTREACHED();
    case BnplIssuerEligibilityForPage::kIsEligible:
    case BnplIssuerEligibilityForPage::
        kTemporarilyEligibleCheckoutAmountNotYetKnown:
      return true;
    case BnplIssuerEligibilityForPage::kNotEligibleIssuerDoesNotSupportMerchant:
    case BnplIssuerEligibilityForPage::kNotEligibleCheckoutAmountTooLow:
    case BnplIssuerEligibilityForPage::kNotEligibleCheckoutAmountTooHigh:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorFailureToGenerateApc:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorMissingServerResponse:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorNegativeAmount:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorAmountMissing:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorMissingCurrency:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorUnsupportedCurrency:
    case BnplIssuerEligibilityForPage::kNotEligibleAmountExtractionErrorTimeout:
      return false;
  }
  NOTREACHED();
}

BnplTosModel::BnplTosModel() = default;

BnplTosModel::BnplTosModel(const BnplTosModel& other) = default;

BnplTosModel::BnplTosModel(BnplTosModel&& other) = default;

BnplTosModel& BnplTosModel::operator=(const BnplTosModel& other) = default;

BnplTosModel& BnplTosModel::operator=(BnplTosModel&& other) = default;

BnplTosModel::~BnplTosModel() = default;

bool BnplTosModel::operator==(const BnplTosModel&) const = default;

std::vector<BnplIssuerContext> GetSortedBnplIssuerContext(
    const AutofillClient& client,
    std::optional<int64_t> checkout_amount,
    std::vector<BnplIssuer> enforced_order) {
  const std::vector<BnplIssuer>& issuers =
      enforced_order.empty() ? client.GetPaymentsAutofillClient()
                                   ->GetPaymentsDataManager()
                                   .GetBnplIssuers()
                             : enforced_order;

  // BNPL issuer merchant allowlists came from the optimization guide; without
  // them no issuer supports the current page.
  std::vector<BnplIssuerContext> result = base::ToVector(
      issuers, [](const BnplIssuer& issuer) -> BnplIssuerContext {
        return {issuer, BnplIssuerEligibilityForPage::
                            kNotEligibleIssuerDoesNotSupportMerchant};
      });

  if (enforced_order.empty()) {
    // Shuffle `result` before sorting so that the order of two
    // equivalently-sorted elements are randomized. This is to ensure there is
    // no implicit preference towards any issuers.
    base::RandomShuffle(result.begin(), result.end());
  }

  // Sort the `BnplIssuerContext` vector so that it follows below rules:
  // 1. Eligible issuers should be in front of uneligible ones in a sorted
  //    vector.
  // 2. Linked issuers must go before unlinked ones if they have the same
  //    eligibility.
  // Note: If one issuer has a payment instrument and the other doesn't,
  //    then one is linked and the other is unlinked.
  std::ranges::stable_sort(result, [](const BnplIssuerContext& rhs,
                                      const BnplIssuerContext& lhs) {
    // Lambda comparator which returns true if `rhs` should be in front of
    // `lhs`.
    // Note: Boolean value `false` is less than boolean value `true`.
    return std::forward_as_tuple(rhs.IsEligible(),
                                 rhs.issuer.payment_instrument().has_value()) >
           std::forward_as_tuple(lhs.IsEligible(),
                                 lhs.issuer.payment_instrument().has_value());
  });

  return result;
}

Suggestion::Icon GetBnplSuggestionIcon(BnplIssuer::IssuerId issuer_id) {
  switch (issuer_id) {
    case BnplIssuer::IssuerId::kBnplAffirm:
      return Suggestion::Icon::kBnplAffirm;
    case BnplIssuer::IssuerId::kBnplAfterpay:
      return Suggestion::Icon::kBnplAfterpay;
    case BnplIssuer::IssuerId::kBnplKlarna:
      return Suggestion::Icon::kBnplKlarna;
    case BnplIssuer::IssuerId::kBnplZip:
      return Suggestion::Icon::kBnplZip;
  }
}

std::u16string GetBnplIssuerSelectionOptionText(
    BnplIssuer::IssuerId issuer_id,
    const std::string& app_locale,
    base::span<const BnplIssuerContext> issuer_contexts) {
  // TODO(crbug.com/403361321): Add a util function that returns all supported
  // locales.
  CHECK_EQ(app_locale, "en-US");
  ::payments::CurrencyFormatter formatter = ::payments::CurrencyFormatter(
      /*currency_code=*/"USD",
      /*locale_name=*/app_locale);
  formatter.SetMaxFractionalDigits(/*max_fractional_digits=*/2);

  BnplIssuerContext issuer_context;
  for (const BnplIssuerContext& current_issuer_context : issuer_contexts) {
    if (current_issuer_context.issuer.issuer_id() == issuer_id) {
      issuer_context = current_issuer_context;
      break;
    }
  }

  // Get the price range in USD as it's the only supported currency for now.
  base::optional_ref<const BnplIssuer::EligiblePriceRange>
      eligible_price_range =
          issuer_context.issuer.GetEligiblePriceRangeForCurrency("USD");
  CHECK(eligible_price_range);

  switch (issuer_context.eligibility) {
    case BnplIssuerEligibilityForPage::kUndefined:
      NOTREACHED();
    case BnplIssuerEligibilityForPage::kIsEligible:
    case BnplIssuerEligibilityForPage::
        kTemporarilyEligibleCheckoutAmountNotYetKnown:
      switch (issuer_id) {
        case BnplIssuer::IssuerId::kBnplAffirm:
        case BnplIssuer::IssuerId::kBnplAfterpay:
          if (base::FeatureList::IsEnabled(
                  features::kAutofillEnablePayNowPayLaterTabs)) {
            return l10n_util::GetStringUTF16(
                IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_AFFIRM_AND_AFTERPAY);
          } else {
            return l10n_util::GetStringUTF16(
                IDS_AUTOFILL_CARD_BNPL_SELECT_PROVIDER_PAYMENT_OPTION_AFFIRM_AND_AFTERPAY);
          }
        case BnplIssuer::IssuerId::kBnplZip:
          if (base::FeatureList::IsEnabled(
                  features::kAutofillEnablePayNowPayLaterTabs)) {
            return l10n_util::GetStringUTF16(
                IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_ZIP);
          } else {
            return l10n_util::GetStringUTF16(
                IDS_AUTOFILL_CARD_BNPL_SELECT_PROVIDER_PAYMENT_OPTION_ZIP);
          }

        case BnplIssuer::IssuerId::kBnplKlarna:
          if (base::FeatureList::IsEnabled(
                  features::kAutofillEnablePayNowPayLaterTabs)) {
            return l10n_util::GetStringUTF16(
                IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_KLARNA);
          } else {
            return l10n_util::GetStringUTF16(
                IDS_AUTOFILL_CARD_BNPL_SELECT_PROVIDER_PAYMENT_OPTION_KLARNA);
          }
      }
      NOTREACHED();
    case BnplIssuerEligibilityForPage::kNotEligibleIssuerDoesNotSupportMerchant:
      if (base::FeatureList::IsEnabled(
              features::kAutofillEnablePayNowPayLaterTabs)) {
        return l10n_util::GetStringUTF16(
            IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_NOT_AVAILABLE_FOR_MERCHANT);
      } else {
        return l10n_util::GetStringUTF16(
            IDS_AUTOFILL_CARD_BNPL_SELECT_PROVIDER_PAYMENT_OPTION_NOT_SUPPORTED_BY_MERCHANT);
      }
    case BnplIssuerEligibilityForPage::kNotEligibleCheckoutAmountTooLow:
      // Divide displayed price by `1'000'000.0` to convert from micros and
      // retain decimals.
      if (base::FeatureList::IsEnabled(
              features::kAutofillEnablePayNowPayLaterTabs)) {
        return l10n_util::GetStringFUTF16(
            IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_CHECKOUT_AMOUNT_TOO_LOW,
            formatter.Format(base::NumberToString(
                eligible_price_range->price_lower_bound / 1'000'000.0)));
      }
      return l10n_util::GetStringFUTF16(
          IDS_AUTOFILL_CARD_BNPL_SELECT_PROVIDER_PAYMENT_OPTION_CHECKOUT_AMOUNT_TOO_LOW,
          formatter.Format(base::NumberToString(
              eligible_price_range->price_lower_bound / 1'000'000.0)));
    case BnplIssuerEligibilityForPage::kNotEligibleCheckoutAmountTooHigh:
      // Divide displayed price by `1'000'000.0` to convert from micros and
      // retain decimals.
      if (base::FeatureList::IsEnabled(
              features::kAutofillEnablePayNowPayLaterTabs)) {
        return l10n_util::GetStringFUTF16(
            IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_CHECKOUT_AMOUNT_TOO_HIGH,
            formatter.Format(base::NumberToString(
                eligible_price_range->price_upper_bound / 1'000'000.0)));
      }
      return l10n_util::GetStringFUTF16(
          IDS_AUTOFILL_CARD_BNPL_SELECT_PROVIDER_PAYMENT_OPTION_CHECKOUT_AMOUNT_TOO_HIGH,
          formatter.Format(base::NumberToString(
              eligible_price_range->price_upper_bound / 1'000'000.0)));
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorFailureToGenerateApc:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorMissingServerResponse:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorAmountMissing:
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorMissingCurrency:
    case BnplIssuerEligibilityForPage::kNotEligibleAmountExtractionErrorTimeout:
      return l10n_util::GetStringUTF16(
          IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_NOT_AVAILABLE_RIGHT_NOW);
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorNegativeAmount:
      // Divide displayed price by `1'000'000.0` to convert from micros and
      // retain decimals.
      return l10n_util::GetStringFUTF16(
          IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_CHECKOUT_AMOUNT_TOO_LOW,
          formatter.Format(base::NumberToString(
              eligible_price_range->price_lower_bound / 1'000'000.0)));
    case BnplIssuerEligibilityForPage::
        kNotEligibleAmountExtractionErrorUnsupportedCurrency:
      return l10n_util::GetStringUTF16(
          IDS_AUTOFILL_CARD_BNPL_PAY_LATER_PAYMENT_OPTION_CURRENCY_NOT_SUPPORTED);
  }
  NOTREACHED();
}

TextWithLink GetBnplUiFooterText() {
  TextWithLink text_with_link;
  std::u16string payments_settings_link_text = l10n_util::GetStringUTF16(
      IDS_AUTOFILL_CARD_BNPL_SELECT_PROVIDER_FOOTNOTE_HIDE_OPTION_PAYMENT_SETTINGS_LINK_TEXT);
  size_t offset = 0;
  text_with_link.text = l10n_util::GetStringFUTF16(
      IDS_AUTOFILL_CARD_BNPL_SELECT_PROVIDER_FOOTNOTE_HIDE_OPTION,
      payments_settings_link_text, &offset);

  text_with_link.offset =
      gfx::Range(offset, offset + payments_settings_link_text.length());

  return text_with_link;
}

bool ShouldShowBnplSuggestions(const AutofillClient& client,
                               FieldType trigger_field_type) {
  // BNPL suggestions required AI-based amount extraction.
  return false;
}

bool IsEligibleForBnpl(const AutofillClient& client) {
  // BNPL issuer merchant allowlists came from the optimization guide; without
  // them no page is eligible.
  return false;
}

bool ShouldShowBnplLinkedPill(const Suggestion& suggestion) {
  const auto* bnpl_payload =
      std::get_if<Suggestion::BnplIssuer>(&suggestion.payload);
  return suggestion.type == SuggestionType::kBnplEntry && bnpl_payload &&
         bnpl_payload->value().payment_instrument().has_value() &&
         base::FeatureList::IsEnabled(
             features::kAutofillEnablePayNowPayLaterTabs);
}

}  // namespace autofill::payments
