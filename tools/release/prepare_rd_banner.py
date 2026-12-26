"""Attach the configured RD HOME audio to an approved CBMD banner."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import wave

ROOT = Path(__file__).resolve().parents[2]


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def prepare(base, output):
    config = json.loads((ROOT / 'project/rd-banner-audio.json').read_text())
    requested_base = base
    selected_manifest = config.get('defaultBannerManifest')
    if selected_manifest:
        manifest = json.loads((ROOT / selected_manifest).read_text())
        base = ROOT / manifest['banner']
        assert sha256(base.read_bytes()) == manifest['bannerSHA256']
    assert sha256((ROOT / config['source']).read_bytes()) == config['sourceSHA256']
    audio = (ROOT / config['cwav']).read_bytes()
    assert sha256(audio) == config['cwavSHA256']
    assert audio[:4] == b'CWAV'
    info = struct.unpack_from('<I', audio, 0x18)[0]
    data = struct.unpack_from('<I', audio, 0x24)[0]
    encoding, loop = struct.unpack_from('<BB', audio, info + 8)
    rate, start, end, _, channels = struct.unpack_from('<5I', audio, info + 12)
    assert (encoding, loop, rate, channels, start, end) == (
        1, 0, 32000, 2, 0, config['frames'])
    wav = ROOT / config['wav']
    assert sha256(wav.read_bytes()) == config['wavSHA256']
    with wave.open(str(wav)) as stream:
        assert (stream.getframerate(), stream.getsampwidth(), stream.getnchannels()) == (32000, 2, 2)
        assert stream.getnframes() == end
        pcm = stream.readframes(end)
    table = info + 28
    for channel in range(channels):
        record = table + struct.unpack_from('<I', audio, table + 8 + channel * 8)[0]
        offset = data + 8 + struct.unpack_from('<I', audio, record + 4)[0]
        expected = b''.join(pcm[i:i+2] for i in range(channel*2, len(pcm), 4))
        assert audio[offset:offset+len(expected)] == expected

    original = base.read_bytes()
    assert original[:4] == b'CBMD'
    offset = struct.unpack_from('<I', original, 0x84)[0]
    assert 0x88 <= offset < len(original)
    assert original[offset:offset+4] == b'CWAV'
    result = original[:offset] + audio
    assert result[:offset] == original[:offset]
    output.parent.mkdir(parents=True, exist_ok=True)
    temporary = output.with_suffix(output.suffix + '.new')
    temporary.write_bytes(result)
    temporary.replace(output)
    receipt = dict(
        base=str(base), baseSHA256=sha256(original),
        requestedBase=str(requested_base), selectedBannerManifest=selected_manifest,
        bannerSHA256=sha256(result), bytes=len(result),
        audioOffset=offset, compressedModelPrefixSHA256=sha256(original[:offset]),
        modelAndAnimationPrefixExact=True, audioSHA256=sha256(audio),
        sourceSHA256=config['sourceSHA256'], encoding='CWAV PCM16',
        sampleRate=rate, channels=channels, frames=end, loop=False,
        durationSeconds=end/rate, pcmToCwavSampleExact=True)
    output.with_suffix(output.suffix + '.json').write_text(json.dumps(receipt, indent=2) + '\n')
    return receipt


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base-banner', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    print(json.dumps(prepare(args.base_banner, args.output), indent=2))
