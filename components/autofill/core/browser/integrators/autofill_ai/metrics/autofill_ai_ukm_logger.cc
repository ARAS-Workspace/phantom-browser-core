// Copyright 2025 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/autofill/core/browser/integrators/autofill_ai/metrics/autofill_ai_ukm_logger.h"

#include <stdint.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "base/check_deref.h"
#include "base/notreached.h"
#include "components/autofill/core/browser/autofill_browser_util.h"
#include "components/autofill/core/browser/autofill_field.h"
#include "components/autofill/core/browser/data_model/autofill_ai/entity_instance.h"
#include "components/autofill/core/browser/data_model/autofill_ai/entity_type.h"
#include "components/autofill/core/browser/data_model/autofill_ai/entity_type_names.h"
#include "components/autofill/core/browser/field_types.h"
#include "components/autofill/core/browser/filling/filling_product.h"
#include "components/autofill/core/browser/form_structure.h"
#include "components/autofill/core/browser/foundations/autofill_client.h"
#include "components/autofill/core/browser/metrics/autofill_metrics_utils.h"
#include "components/autofill/core/browser/permissions/autofill_ai/autofill_ai_permission_utils.h"
#include "components/autofill/core/common/form_field_data.h"
#include "components/autofill/core/common/mojom/autofill_types.mojom-shared.h"
#include "components/autofill/core/common/signatures.h"
#include "components/optimization_guide/proto/features/common_quality_data.pb.h"
#include "components/optimization_guide/proto/features/forms_classifications.pb.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"
#include "services/metrics/public/cpp/ukm_builders.h"
#include "services/metrics/public/cpp/ukm_source_id.h"

namespace autofill {

namespace {

optimization_guide::proto::AutofillAiPromptUserDecision GetUserDecision(
    AutofillClient::AutofillAiBubbleResult result) {
  switch (result) {
    case AutofillClient::AutofillAiBubbleResult::kAccepted:
    case AutofillClient::AutofillAiBubbleResult::kEditAccepted:
      return optimization_guide::proto::
          AUTOFILL_AI_PROMPT_USER_DECISION_ACCEPTED;
    case AutofillClient::AutofillAiBubbleResult::kCancelled:
    case AutofillClient::AutofillAiBubbleResult::kClosed:
      return optimization_guide::proto::
          AUTOFILL_AI_PROMPT_USER_DECISION_DECLINED;
    case AutofillClient::AutofillAiBubbleResult::kNotInteracted:
    case AutofillClient::AutofillAiBubbleResult::kLostFocus:
    case AutofillClient::AutofillAiBubbleResult::kUnknown:
      return optimization_guide::proto::
          AUTOFILL_AI_PROMPT_USER_DECISION_IGNORED;
  }
  NOTREACHED();
}

optimization_guide::proto::AutofillAiPromptType GetPromptType(
    AutofillClient::AutofillAiImportPromptType prompt_type) {
  switch (prompt_type) {
    case AutofillClient::AutofillAiImportPromptType::kSave:
      return optimization_guide::proto::AUTOFILL_AI_PROMPT_TYPE_SAVE_ENTITY;
    case AutofillClient::AutofillAiImportPromptType::kUpdate:
      return optimization_guide::proto::AUTOFILL_AI_PROMPT_TYPE_UPDATE_ENTITY;
    case AutofillClient::AutofillAiImportPromptType::kMigrate:
      return optimization_guide::proto::AUTOFILL_AI_PROMPT_TYPE_MIGRATE_ON_SAVE;
  }
}

optimization_guide::proto::AutofillAiEntityStorageType GetStorageType(
    EntityInstance::RecordType record_type) {
  switch (record_type) {
    case EntityInstance::RecordType::kLocal:
      return optimization_guide::proto::AUTOFILL_AI_ENTITY_STORAGE_TYPE_LOCAL;
    case EntityInstance::RecordType::kServerWallet:
      return optimization_guide::proto::AUTOFILL_AI_ENTITY_STORAGE_TYPE_WALLET;
    case EntityInstance::RecordType::kPersonalContext:
      return optimization_guide::proto::AUTOFILL_AI_ENTITY_STORAGE_TYPE_UNKNOWN;
  }
}

}  // namespace

AutofillAiUkmLogger::AutofillAiUkmLogger(AutofillClient* client)
    : client_(CHECK_DEREF(client)) {}

AutofillAiUkmLogger::~AutofillAiUkmLogger() = default;

void AutofillAiUkmLogger::LogKeyMetrics(ukm::SourceId ukm_source_id,
                                        const FormStructure& form,
                                        EntityType entity_type,
                                        bool data_to_fill_available,
                                        bool suggestions_shown,
                                        bool suggestion_filled,
                                        bool edited_autofilled_field,
                                        bool opt_in_status) {
  const int autofill_filled_field_count = std::ranges::count_if(
      form, [&](const std::unique_ptr<AutofillField>& field) {
        switch (field->filling_product()) {
          case FillingProduct::kAddress:
          case FillingProduct::kCreditCard:
          case FillingProduct::kMerchantPromoCode:
          case FillingProduct::kIban:
          case FillingProduct::kPassword:
          case FillingProduct::kAutofillAi:
          case FillingProduct::kLoyaltyCard:
          case FillingProduct::kIdentityCredential:
          case FillingProduct::kOneTimePassword:
            return true;
          case FillingProduct::kAutocomplete:
          case FillingProduct::kDataList:
          case FillingProduct::kPasskey:
          case FillingProduct::kAtMemory:
          case FillingProduct::kNone:
            return false;
        }
      });
  const int autofill_ai_filled_field_count = std::ranges::count(
      form, FillingProduct::kAutofillAi, &AutofillField::filling_product);

  const bool perfect_filling = IsFormStructurePerfectlyFilled(form);

  if (!CanLogUkm(ukm_source_id)) {
    return;
  }

  ukm::builders::AutofillAi_KeyMetrics builder(ukm_source_id);
  builder.SetFormSignature(HashFormSignature(form.form_signature()))
      .SetFormSessionIdentifier(
          autofill_metrics::FormGlobalIdToHash64Bit(form.global_id()))
      .SetFillingReadiness(data_to_fill_available)
      .SetFillingAssistance(suggestion_filled)
      .SetOptInStatus(opt_in_status)
      .SetAutofillFilledFieldCount(autofill_filled_field_count)
      .SetAutofillAiFilledFieldCount(autofill_ai_filled_field_count)
      .SetEntityType(std::to_underlying(entity_type.name()));
  if (suggestions_shown) {
    builder.SetFillingAcceptance(suggestion_filled);
  }
  if (suggestion_filled) {
    builder.SetFillingCorrectness(!edited_autofilled_field)
        .SetPerfectFilling(perfect_filling);
  }
  builder.Record(client_->GetUkmRecorder());
}

void AutofillAiUkmLogger::LogImportPromptResult(
    const FormData& form,
    AutofillClient::AutofillAiImportPromptType prompt_type,
    EntityType entity_type,
    EntityInstance::RecordType record_type,
    AutofillClient::AutofillAiBubbleResult result,
    ukm::SourceId ukm_source_id) {
  uint64_t form_session_id =
      autofill_metrics::FormGlobalIdToHash64Bit(form.global_id());

  if (!CanLogUkm(ukm_source_id)) {
    return;
  }
  ukm::builders::AutofillAi_UserPromptMetrics(ukm_source_id)
      .SetFormSessionIdentifier(form_session_id)
      .SetFormSignature(CalculateFormSignature(form).value())
      .SetEntityType(std::to_underlying(entity_type.name()))
      .SetStorageType(GetStorageType(record_type))
      .SetPromptType(GetPromptType(prompt_type))
      .SetResult(GetUserDecision(result))
      .Record(client_->GetUkmRecorder());
}

void AutofillAiUkmLogger::LogFieldEvent(ukm::SourceId ukm_source_id,
                                        const FormStructure& form,
                                        const AutofillField& field,
                                        EntityType entity_type,
                                        EntityInstance::RecordType record_type,
                                        EventType event_type) {
  const uint64_t form_session_identifier =
      autofill_metrics::FormGlobalIdToHash64Bit(form.global_id());
  const int form_event_order = field_event_count_per_form_[form.global_id()]++;
  const uint64_t field_session_identifier =
      autofill_metrics::FieldGlobalIdToHash64Bit(field.global_id());
  const FieldTypeSet field_types = field.Type().GetTypes();
  const FieldTypeSet ai_field_types = field.Type().GetAutofillAiTypes();

  if (!CanLogUkm(ukm_source_id)) {
    return;
  }

  auto next_field_type = [&field_types, it = field_types.begin()]() mutable {
    return it != field_types.end() ? std::optional<int64_t>(*it++)
                                   : std::nullopt;
  };
  auto next_ai_field_type = [&ai_field_types,
                             it = ai_field_types.begin()]() mutable {
    return it != ai_field_types.end() ? std::optional<int64_t>(*it++)
                                      : std::nullopt;
  };
  using UkmEvent = ukm::builders::AutofillAi_FieldEvent;
  auto maybe_set = [](UkmEvent& event, auto setter,
                      std::optional<int64_t> value) {
    if (value.has_value()) {
      std::invoke(setter, event, *value);
    }
  };
  UkmEvent e(ukm_source_id);
  e.SetFormSignature(HashFormSignature(form.form_signature()));
  e.SetFormSessionIdentifier(form_session_identifier);
  e.SetFormSessionEventOrder(form_event_order);
  e.SetFieldSignature(HashFieldSignature(field.GetFieldSignature()));
  e.SetFieldSessionIdentifier(field_session_identifier);
  e.SetFormatStringSource(std::to_underlying(field.format_string_source()));
  maybe_set(e, &UkmEvent::SetFieldType, next_field_type());
  maybe_set(e, &UkmEvent::SetFieldType2, next_field_type());
  maybe_set(e, &UkmEvent::SetFieldType3, next_field_type());
  maybe_set(e, &UkmEvent::SetFieldType4, next_field_type());
  maybe_set(e, &UkmEvent::SetAiFieldType, next_ai_field_type());
  maybe_set(e, &UkmEvent::SetAiFieldType2, next_ai_field_type());
  maybe_set(e, &UkmEvent::SetAiFieldType3, next_ai_field_type());
  maybe_set(e, &UkmEvent::SetAiFieldType4, next_ai_field_type());
  e.SetEventType(std::to_underlying(event_type));
  e.SetEntityType(std::to_underlying(entity_type.name()));
  e.Record(client_->GetUkmRecorder());
}

bool AutofillAiUkmLogger::CanLogUkm(ukm::SourceId ukm_source_id) const {
  return client_->GetUkmRecorder() != nullptr &&
         ukm_source_id != ukm::kInvalidSourceId;
}

}  // namespace autofill
