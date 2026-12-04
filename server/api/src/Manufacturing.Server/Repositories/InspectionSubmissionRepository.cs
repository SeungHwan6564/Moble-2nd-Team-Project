// 검증된 검사 결과를 기존 DB 테이블에 기록하는 SQL 구현이다.
// passages → inspection_results → defect_details 순서로 외래 키를 연결하며 같은 트랜잭션 안에서 처리한다.
using System.Globalization;
using System.Text.Json;
using Manufacturing.Server.Data;
using Manufacturing.Server.DTOs;
using Manufacturing.Server.Services;
using MySqlConnector;

namespace Manufacturing.Server.Repositories;

// 기존 9테이블 스키마만 사용한다. 테이블 생성·ALTER·seed는 수행하지 않는다.
public sealed class InspectionSubmissionRepository(InspectionDatabase database) : IInspectionSubmissionRepository
{
    public async Task<IInspectionSubmissionSession> OpenAsync(CancellationToken cancellationToken) => new Session(await InspectionWriteTransaction.OpenAsync(database, cancellationToken));
    private sealed class Session(InspectionWriteTransaction unit) : IInspectionSubmissionSession
    {
        private MySqlConnection connection => unit.Connection;
        private MySqlTransaction transaction => unit.Transaction;

        public async Task<IReadOnlyList<ExistingSubmission>> FindAsync(string inspectionId, string requestId, CancellationToken cancellationToken)
        {
            await using var cmd = Command("""
                SELECT id,request_id,finalization_request_id,payload_hash,
                    CASE final_judgment WHEN 'OK' THEN 'PASS' WHEN 'NG' THEN 'DEFECT' ELSE 'HOLD' END
                FROM passages
                WHERE request_id=@inspection OR finalization_request_id=@request
                """, ("@inspection", inspectionId), ("@request", requestId));
            await using var reader = await cmd.ExecuteReaderAsync(cancellationToken);
            var result = new List<ExistingSubmission>();
            while (await reader.ReadAsync(cancellationToken))
                result.Add(new(reader.GetInt32(0), reader.GetString(1), reader.IsDBNull(2) ? null : reader.GetString(2), reader.GetString(3), reader.GetString(4)));
            return result;
        }

        public async Task<bool> IsWorkOrderRunningAsync(int workOrderId, CancellationToken cancellationToken)
        {
            await using var cmd = Command("SELECT status FROM work_orders WHERE id=@id FOR UPDATE", ("@id", workOrderId));
            return (await cmd.ExecuteScalarAsync(cancellationToken)) as string == "RUNNING";
        }

        public async Task<int> InsertAsync(ValidatedSubmission s, IReadOnlyDictionary<string, string> paths, CancellationToken cancellationToken)
        {
            var b = s.Metadata.Bundle!;
            DateTime now = DateTime.UtcNow;
            DateTime started = b.Cameras!.Where(c => c!.InspectedAt is not null).Min(c => DateTimeOffset.Parse(c!.InspectedAt!, CultureInfo.InvariantCulture).UtcDateTime);
            string component = b.ComponentType == "CAMERA_MODULE" ? "RASPBERRY_PI_CAMERA_MODULE" : b.ComponentType!;
            // JSON inspection_id → passages.request_id, JSON request_id → finalization_request_id로 기존 DB 열에 대응한다.
            await using var passage = Command("""
                INSERT INTO passages (work_order_id,component_type,created_at,final_judgment,final_policy_version,
                finalization_source,finalized_at,finalization_request_id,finalization_payload_hash,request_id,payload_hash)
                VALUES (@work,@component,@created,@judgment,'bundle-defect-first-v1','VISION_PC',@now,@request,@hash,@inspection,@hash)
                """, ("@work", s.Metadata.WorkOrderId), ("@component", component), ("@created", started), ("@judgment", Judgment(s.FinalJudgment)), ("@now", now), ("@request", b.RequestId), ("@hash", s.PayloadHash), ("@inspection", b.InspectionId));
            await passage.ExecuteNonQueryAsync(cancellationToken);
            int id = checked((int)passage.LastInsertedId);
            // 상위 회차의 DB 자동 번호를 채널 결과에 연결한다. 검사 비대상 채널은 DB 결과 행을 만들지 않는다.
            foreach (var item in b.Cameras!.Where(c => c!.Status != "NOT_REQUIRED").OrderBy(c => c!.Position))
            {
                var c = item!;
                string measurements = JsonSerializer.Serialize(
                    new
                    {
                        inspection_id = b.InspectionId,
                        upload_request_id = b.RequestId,
                        contract_version = s.Metadata.ContractVersion,
                        status = c.Status,
                        reason = c.Reason,
                        top_model_version = s.Metadata.TopModelVersion,
                        process_context = b.ProcessContext,
                        image_sha256 = s.ImageHashes[c.Position!]
                    },
                    InspectionSubmissionService.JsonOptions
                );
                await using var result = Command("""
                    INSERT INTO inspection_results (passage_id,position,inspection_item,judgment,criteria_version,
                    source,measurements,image_path,inspected_at,received_at,request_id,payload_hash)
                    VALUES (@passage,@position,@item,@judgment,@criteria,'VISION_PC',@measurements,@image,@inspected,@now,@request,@hash)
                    """, ("@passage", id), ("@position", c.Position), ("@item", c.Position == "TOP" ? "TOP_INSPECTION" : "MISSING_CHECK"), ("@judgment", Judgment(c.Status!)), ("@criteria", c.CriteriaVersion), ("@measurements", measurements), ("@image", paths[c.Position!]), ("@inspected", DateTimeOffset.Parse(c.InspectedAt!, CultureInfo.InvariantCulture).UtcDateTime), ("@now", now), ("@request", b.RequestId + ":" + c.Position), ("@hash", s.PayloadHash));
                await result.ExecuteNonQueryAsync(cancellationToken);
                long resultId = result.LastInsertedId;
                // 채널 결과 ID 아래에 누락 상세를 각각 추가한다. API용 불량 이름은 DB 코드로 변환한다.
                foreach (var defect in c.Defects!)
                {
                    string dbType = defect!.DefectType switch
                    {
                        "MCP_PIN_MISSING" => "PIN_MISSING",
                        "MCP_LABEL_MISSING" => "LABEL_MISSING",
                        "CAM_LENS_MISSING" => "LENS_MISSING",
                        _ => throw new InvalidOperationException()
                    };
                    await using var detail = Command("""
                        INSERT INTO defect_details (inspection_result_id,defect_type,location,pin_number)
                        VALUES (@result,@type,@location,@pin)
                        """, ("@result", resultId), ("@type", dbType), ("@location", c.Position), ("@pin", defect.PinNumber));
                    await detail.ExecuteNonQueryAsync(cancellationToken);
                }
            }

            return id;
        }

        public Task CommitAsync(CancellationToken cancellationToken) => unit.CommitAsync(cancellationToken);
        private MySqlCommand Command(string sql, params (string Name, object? Value)[] values)
        {
            var cmd = new MySqlCommand(sql, connection, transaction);
            foreach (var (name, value) in values)
                cmd.Parameters.AddWithValue(name, value ?? DBNull.Value);
            return cmd;
        }

        public ValueTask DisposeAsync() => unit.DisposeAsync();
    }

    // API와 기존 DB의 판정 이름 차이를 이 경계에서 변환한다.
    private static string Judgment(string value) => value switch
    {
        "PASS" => "OK",
        "DEFECT" => "NG",
        "HOLD" => "UNDECIDABLE",
        _ => throw new ArgumentException("미완료 판정")
    };
}
