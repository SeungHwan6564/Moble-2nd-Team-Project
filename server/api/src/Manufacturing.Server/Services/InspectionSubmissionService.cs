// 업로드 metadata와 PNG의 규약을 검증하고 중복 비교용 요청 지문을 만든다.
// DB 존재 확인·파일 쓰기는 수행하지 않으며 실제 저장 단계와 분리한다.
using System.Buffers.Binary;
using System.Collections;
using System.IO.Compression;
using System.ComponentModel.DataAnnotations;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Manufacturing.Server.DTOs;

namespace Manufacturing.Server.Services;

public sealed class InspectionSubmissionService(InspectionBundleService bundles)
{
    public const long MaxImageBytes = 5 * 1024 * 1024;
    public const long MaxRequestBytes = 16 * 1024 * 1024;
    public const int MaxMetadataBytes = 32 * 1024;
    public static readonly JsonSerializerOptions JsonOptions = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
        UnmappedMemberHandling = System.Text.Json.Serialization.JsonUnmappedMemberHandling.Disallow,
        MaxDepth = 16
    };
    public List<string> ValidateMetadata(InspectionSubmissionRequest request)
    {
        var errors = new List<string>();
        ValidateObject(request, "metadata", errors);
        if (errors.Count != 0)
            return errors;
        if (string.IsNullOrWhiteSpace(request.TopModelVersion))
            errors.Add("실제 TOP 모델 버전이 필요합니다.");
        errors.AddRange(bundles.Validate(request.Bundle!));
        if (errors.Count != 0)
            return errors;
        if (bundles.GetExecutionStatus(request.Bundle!) != "COMPLETED")
            errors.Add("최종 저장용 요청은 필수 검사가 끝난 뒤 전송해 주세요. PENDING·ERROR는 최종 저장 대상이 아닙니다.");
        foreach (var camera in request.Bundle!.Cameras!)
        {
            if (camera!.ImagePath is not null)
                errors.Add("image_path는 null로 보내 주세요. 실제 이미지 경로는 서버가 생성합니다.");
            if (camera.InspectedAt is not null && DateTimeOffset.Parse(camera.InspectedAt, System.Globalization.CultureInfo.InvariantCulture).UtcDateTime.Year < 1000)
                errors.Add("검사 시각은 UTC 기준 MySQL DATETIME 범위(1000년 이상)여야 합니다.");
        }

        return errors;
    }

    // multipart 안의 JSON은 일반 Body 바인딩과 달라 DTO 속성의 검증을 중첩 목록까지 직접 순회한다.
    private static void ValidateObject(object value, string path, List<string> errors)
    {
        var results = new List<ValidationResult>();
        Validator.TryValidateObject(value, new ValidationContext(value), results, true);
        errors.AddRange(results.Select(r => $"{path}: {r.ErrorMessage}"));
        foreach (var property in value.GetType().GetProperties())
        {
            object? child = property.GetValue(value);
            if (child is null or string || child.GetType().IsValueType)
                continue;
            if (child is IEnumerable items)
            {
                int index = 0;
                foreach (object? item in items)
                {
                    if (item is not null)
                        ValidateObject(item, $"{path}.{property.Name}[{index}]", errors);
                    index++;
                }
            }
            else
                ValidateObject(child, $"{path}.{property.Name}", errors);
        }
    }

    // JSON 공백·속성 순서·채널/불량 목록 순서에 영향을 받지 않는 요청 지문.
    public string Fingerprint(InspectionSubmissionRequest request, IReadOnlyDictionary<string, string> imageHashes)
    {
        var b = request.Bundle!;
        var canonical = new
        {
            request.ContractVersion,
            request.WorkOrderId,
            request.TopModelVersion,
            b.SchemaVersion,
            b.InspectionId,
            b.RequestId,
            b.ComponentType,
            b.ProcessContext,
            Cameras = b.Cameras!.OrderBy(c => c!.Position, StringComparer.Ordinal).Select(c => new
            {
                c!.Position,
                c.Status,
                c.CriteriaVersion,
                InspectedAt = c.InspectedAt is null ? null : DateTimeOffset.Parse(c.InspectedAt, System.Globalization.CultureInfo.InvariantCulture).ToUniversalTime().ToString("O"),
                c.Reason,
                Defects = c.Defects!.OrderBy(d => d!.DefectType, StringComparer.Ordinal).ThenBy(d => d!.PinNumber).Select(d => new { d!.DefectType, d.PinNumber }),
                ImageSha256 = imageHashes.GetValueOrDefault(c.Position!)
            })
        };
        return Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(JsonSerializer.Serialize(canonical, JsonOptions)))).ToLowerInvariant();
    }

    // OpenCV의 8비트 RGB/RGBA PNG 계약: 청크·CRC·압축 스트림·행 길이·필터를 검증한다.
    public static bool IsPng(ReadOnlySpan<byte> bytes)
    {
        ReadOnlySpan<byte> signature = [137, 80, 78, 71, 13, 10, 26, 10];
        if (bytes.Length < 57 || !bytes[..8].SequenceEqual(signature))
            return false;
        int offset = 8;
        bool header = false, data = false, dataEnded = false;
        uint width = 0, height = 0;
        int channels = 0;
        using var compressed = new MemoryStream();
        while (offset <= bytes.Length - 12)
        {
            uint length = BinaryPrimitives.ReadUInt32BigEndian(bytes.Slice(offset, 4));
            if (length > (uint)(bytes.Length - offset - 12))
                return false;
            int n = (int)length;
            var type = bytes.Slice(offset + 4, 4);
            var content = bytes.Slice(offset + 8, n);
            if (Crc32(bytes.Slice(offset + 4, n + 4)) != BinaryPrimitives.ReadUInt32BigEndian(bytes.Slice(offset + 8 + n, 4)))
                return false;
            if (!header)
            {
                if (!type.SequenceEqual("IHDR"u8) || n != 13)
                    return false;
                width = BinaryPrimitives.ReadUInt32BigEndian(content[..4]);
                height = BinaryPrimitives.ReadUInt32BigEndian(content.Slice(4, 4));
                if (width is 0 or > 8192 || height is 0 or > 8192 || (ulong)width * height > 20000000)
                    return false;
                if (content[8] != 8 || content[9] is not (2 or 6) || content[10] != 0 || content[11] != 0 || content[12] != 0)
                    return false;
                channels = content[9] == 2 ? 3 : 4;
                header = true;
            }
            else if (type.SequenceEqual("IHDR"u8))
                return false;
            if (type.SequenceEqual("IDAT"u8))
            {
                if (dataEnded)
                    return false;
                if (n > 0)
                {
                    data = true;
                    compressed.Write(content);
                }
            }
            else
            {
                if (data)
                    dataEnded = true;
                // 알려지지 않은 필수 청크는 허용하지 않는다. PLTE는 RGB PNG에서 선택 가능하다.
                if ((type[0] & 32) == 0 && !type.SequenceEqual("IHDR"u8) && !type.SequenceEqual("IEND"u8) && !type.SequenceEqual("PLTE"u8))
                    return false;
            }

            offset += n + 12;
            if (type.SequenceEqual("IEND"u8))
                return n == 0 && data && offset == bytes.Length && CheckRaster(compressed, width, height, channels);
        }

        return false;
    }

    // 확장자나 PNG 서명만 믿지 않고 압축 해제 크기·행별 필터를 확인해 손상·과도한 크기를 거절한다.
    private static bool CheckRaster(MemoryStream compressed, uint width, uint height, int channels)
    {
        compressed.Position = 0;
        long stride = (long)width * channels + 1;
        long expected = stride * height;
        try
        {
            using var decoder = new ZLibStream(compressed, CompressionMode.Decompress, leaveOpen: true);
            var buffer = new byte[65536];
            long total = 0;
            int count;
            while ((count = decoder.Read(buffer)) != 0)
            {
                if (total + count > expected)
                    return false;
                long firstFilter = (stride - total % stride) % stride;
                for (long i = firstFilter; i < count; i += stride)
                    if (buffer[(int)i] > 4)
                        return false;
                total += count;
            }

            return total == expected;
        }
        catch (InvalidDataException)
        {
            return false;
        }
    }

    private static uint Crc32(ReadOnlySpan<byte> bytes)
    {
        uint crc = 0xffffffff;
        foreach (byte b in bytes)
        {
            crc ^= b;
            for (int i = 0; i < 8; i++)
                crc = (crc >> 1) ^ ((crc & 1) == 0 ? 0 : 0xedb88320);
        }

        return ~crc;
    }
}
