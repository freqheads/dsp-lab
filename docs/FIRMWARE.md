# Firmware analysis and pluggable DSP chips

Firmware analysis has three separate concerns:

1. **Shared mechanisms:** words, bounded records/chunks, sparse memory, trace comparison, provenance, decoder transport.
2. **Architecture backend:** instruction encoding, word width, address stride, processor disassembly library.
3. **Device adapter:** update-container dialect, boot/loader commands, address maps, table identities, firmware versions and validation criteria.

DSP Lab provides the first layer and a backend contract for the second. The
third stays with the consuming project. Architecture-specific code can be
reused by devices using the same processor without adding their firmware rules
to DSP Lab. All examples below use synthetic data.

## Run a complete example

```sh
python examples/firmware_workflow.py --output /tmp/dsp-lab-firmware-demo
python examples/custom_chip.py
```

The workflow creates a synthetic chunk, decodes words, writes named memory,
builds a listing, compares traces, and records version/provenance in one report.
No firmware archive, emulator, plugin, NumPy, or commercial tool is required.
See [the example sources](../examples/README.md) and [API reference](reference.md).

## Read words without assuming a chip

```python
from dsp_lab.firmware import WordFormat, WordReader, decode_words, encode_words

format = WordFormat(storage_bytes=4, payload_bits=20, byteorder='little', signed=True)
data = encode_words([-524288, -1, 0, 524287], format)
assert decode_words(data, format) == [-524288, -1, 0, 524287]
reader = WordReader(data, format, base_address=0x100, address_step=4)
assert reader.word_at(0x104) == -1
```

`storage_bytes` describes the file/debugger slot; `payload_bits` describes the
meaningful value. Endianness is explicit. `signed` interprets the payload sign
bit; storage padding must be zero. `bit_offset` supports left-justified payloads
or low padding. `WordReader[index]` uses word indices and validates selected
words lazily; `.word_at(address)` applies base/stride and rejects misalignment.
`decode_words` validates the entire input and optionally checks `expected_words`.
`encode_words` validates signed/unsigned range before representing each payload.

CLI equivalent for a local binary:

```sh
dsp-lab firmware words snapshot.bin --storage-bytes 4 --payload-bits 20 \
  --byteorder little --signed --output snapshot-words.json
```

These word values are analysis artifacts. Choose your own output location and
storage policy; commands do not upload data or alter the source image.

## Parse chunks and records

```python
from dsp_lab.firmware import ChunkSpec, iter_chunks, iter_record_payloads

blob = b'DATA' + (3).to_bytes(4, 'big') + b'abc' + b'\0'
for chunk in iter_chunks(blob, spec=ChunkSpec(alignment=2)):
    print(chunk.tag, chunk.payload_offset, chunk.payload)
```

Specify tag/length field widths, length endianness, alignment and whether lengths
include headers. Alignment is relative to `start`. The iterator checks headers,
payload extents and required padding. A caller validates its own magic and
passes the payload range using `start`/`end`. There is no universal FORM/IFF
assumption: related formats can have different type prefixes or padding rules.

`iter_record_payloads(data, record_size=..., payload_offset=..., payload_size=...,
trailer_bytes=...)` yields `(index, record_offset, payload)`. Counter validation,
record tags and checksums are device policy, implemented around this iterator.

```sh
dsp-lab firmware chunks container.bin --start 8 --alignment 1 --output chunks.json
```

Chunk reports include exact tag bytes as hex, readable tags, byte offsets,
payload lengths and hashes, rather than copying the complete payload into the
report. Output must differ from the input path.

## Reconstruct and diff memory

```python
from dsp_lab.firmware import SparseMemory

memory = SparseMemory(word_bits=16, spaces=['program', 'data'])
memory.write('program', 0x100, [1, 2, 3], address_step=2)
assert memory.read('program', 0x100, 3, address_step=2) == [1, 2, 3]
```

Spaces are arbitrary names. `address_step` specifies address-unit spacing
between words; the device decides whether those units mean bytes or words.
Writes validate all words before changing the image. Select `overlap='error'`,
`'replace'`, or `'verify'` (identical overlapping words only). The return value is
the list of overwritten/present addresses. Missing reads raise `KeyError` unless
`fill` is supplied. `.to_dict()` detaches a report-friendly copy;
`.diff(other)` returns ordered `MemoryDifference(space,address,before,after)`
records, with `None` for absent words. JSON object keys become strings when a
memory dictionary is serialized; the in-memory API uses integer addresses.

The generic memory class has no loader opcodes or hardcoded P/X/Y/external
boundary. A device parser decodes its command stream and calls `.write()`.

## Implement another chip backend

```python
from dsp_lab.firmware import Architecture, Instruction, BackendRegistry, disassemble

class ExampleBackend:
    architecture = Architecture('example8', word_bits=8, address_step=1)

    def disassemble(self, words, *, base_address):
        for offset, word in enumerate(words):
            yield Instruction(base_address + offset, (word,), f'.word 0x{word:02x}')

registry = BackendRegistry()
registry.register('example8', ExampleBackend)
listing = list(disassemble([1, 2], registry.create('example8'), base_address=0x100))
```

A backend receives all unsigned words and a base address in one call. Batch
operation supports an existing native library or one external decoder process.
It returns ordered `Instruction` records with address, exact consumed input
words and text. Variable-length instructions contain multiple words. The common
driver rejects gaps, invented words, zero progress and incomplete coverage.
Consume the iterator fully to validate all input. A listing alone does not prove
reachability or distinguish executable code from embedded data.

The [fictional 16-bit example](../examples/custom_chip.py) demonstrates a
variable-length instruction and address stride without proprietary code.
The built-in `hex-words` backend provides a lossless raw listing when a decoder
is unavailable; it makes no instruction-semantics claim.

To distribute a backend separately, expose a factory via a standard entry point:

```toml
[project.entry-points."dsp_lab.disassemblers"]
example8 = "my_decoder:ExampleBackend"
```

Call `registry.load_entry_points()` explicitly, then `registry.create('example8',
**options)`. Constructing a registry does not import installed plugins. Duplicate
names fail unless explicitly replaced when registering. Backend-specific options
belong in its factory rather than shared chip-specific flags.

CLI users can select installed backends with `--load-backends` and pass a JSON
constructor object through `--backend-options`:

```sh
dsp-lab firmware disassemble input.words --word-bits 16 --base-address 0x100 \
  --backend hex-words --output listing.json
```

For binary rather than hexadecimal text, select `--input-format binary`, provide
`--byteorder`, and optionally specify a wider `--storage-bytes` slot. A real
backend supplies its own word width through its `Architecture` descriptor.

## External C++/Rust/executable backends

`JsonCommandBackend(architecture=..., command=[...], timeout=30)` executes one
argv command, without a shell. Its stdin receives:

```json
{"schema_version":1,"architecture":"example16","word_bits":16,"address_step":2,"base_address":256,"words":[1,42]}
```

The executable writes only a JSON instruction list to stdout:

```json
[{"address":256,"words":[1,42],"text":"literal 42"}]
```

Use stderr for diagnostics. Nonzero exit status, malformed JSON, timeout and
coverage errors propagate; do not turn a failed decode into an empty successful
listing. The request schema is versioned independently of the package:
[request schema](schemas/disassembler-request.schema.json) and
[response schema](schemas/disassembler-response.schema.json). A C++ backend can
use its normal JSON library; it does not need Python embedding.

The optional `Dsp56300Backend(executable=...)` adapts the packaged DSP56300 C++
driver's native listing format. It carries processor word/address rules and
no TI2 memory map. See [C++ build details](CPP.md) for its optional upstream
disassembler dependency. Other processors need only another backend factory.

## Compare traces

```python
from dsp_lab.firmware import compare_traces
report = compare_traces([{'sample':12,'state':3}], [{'sample':12,'state':3}],
                        fields=['sample','state'])
assert report['matched']
```

Rows are mappings; callers select numeric fields. Defaults compare integers
exactly, including values above float's exact-integer range. Nonzero `atol` or
`rtol` explicitly opts into approximation. Missing fields, nonfinite values and
unequal row counts raise errors. The report includes compared-value and mismatch
counts and up to `max_differences` detailed records. `read_jsonl_trace(path)`
reads JSON-object lines; register meanings and device trace schemas remain local.

## Ownership and verification

Shared tests use synthetic words, chunks, memory writes and trace rows. A device
repository keeps firmware versions, addresses, boot commands, extracted tables,
model selection, expected samples and its own regression tests. The DSP56300
transport test uses a synthetic listing, not a real firmware run. Real decoder,
firmware and hardware validation is separate evidence.
