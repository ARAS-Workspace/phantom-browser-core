// Copyright 2025 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/autofill/core/browser/suggestions/payments/iban_suggestion_generator.h"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/callback.h"
#include "base/functional/function_ref.h"
#include "build/buildflag.h"
#include "components/autofill/core/browser/autofill_browser_util.h"
#include "components/autofill/core/browser/autofill_field.h"
#include "components/autofill/core/browser/data_manager/payments/payments_data_manager.h"
#include "components/autofill/core/browser/field_types.h"
#include "components/autofill/core/browser/metrics/payments/iban_metrics.h"
#include "components/autofill/core/browser/payments/iban_manager.h"
#include "components/autofill/core/browser/suggestions/payments/payments_suggestion_generator_util.h"
#include "components/autofill/core/browser/suggestions/suggestion.h"
#include "components/autofill/core/browser/suggestions/suggestion_type.h"
#include "components/autofill/core/common/form_data.h"

namespace autofill {

IbanSuggestionGenerator::IbanSuggestionGenerator() = default;
IbanSuggestionGenerator::~IbanSuggestionGenerator() = default;

void IbanSuggestionGenerator::GenerateSuggestions(
    const FormData& form,
    const FormFieldData& trigger_field,
    const FormStructure* form_structure,
    const AutofillField* trigger_autofill_field,
    AutofillClient& client,
    base::OnceCallback<void(ReturnedSuggestions)> callback) {
  GenerateSuggestions(
      form, trigger_field, form_structure, trigger_autofill_field, client,
      [&callback](ReturnedSuggestions returned_suggestions) {
        std::move(callback).Run(std::move(returned_suggestions));
      });
}

void IbanSuggestionGenerator::GenerateSuggestions(
    const FormData& form,
    const FormFieldData& trigger_field,
    const FormStructure* form_structure,
    const AutofillField* trigger_autofill_field,
    AutofillClient& client,
    base::FunctionRef<void(ReturnedSuggestions)> callback) {
  if (client.IsAutofillTypeBlockedByPolicy(
          client.GetLastCommittedPrimaryMainFrameURL(),
          AutofillClient::AutofillPolicyDataCategory::kPayments)) {
    callback({SuggestionDataSource::kIban, {}});
    return;
  }

  // The field is eligible only if it's focused on an IBAN field.
  if (!trigger_autofill_field ||
      !trigger_autofill_field->Type().GetTypes().contains(IBAN_VALUE)) {
    callback({SuggestionDataSource::kIban, {}});
    return;
  }
  if (!client.GetPaymentsAutofillClient()
           ->GetPaymentsDataManager()
           .IsAutofillPaymentMethodsEnabled()) {
    callback({SuggestionDataSource::kIban, {}});
    return;
  }
  // The single-field IBAN blocklist came from the optimization guide; without
  // it every page counts as blocked.
  autofill_metrics::LogIbanSuggestionBlockListStatusMetric(
      autofill_metrics::IbanSuggestionBlockListStatus::kBlocked);
  callback({SuggestionDataSource::kIban, {}});
}

}  // namespace autofill
