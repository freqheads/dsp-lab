"""Human-facing firmware commands built on the same public Python APIs."""
from dataclasses import asdict
import hashlib
import json
from pathlib import Path
from .words import WordFormat, decode_words, read_hex_words
from .containers import ChunkSpec, iter_chunks
from .backends import BackendRegistry, Dsp56300Backend, disassemble
from ..provenance import sha256, toolchain, write_json


def add_parser(commands):
    """Attach firmware subcommands to an existing argparse subparser collection."""
    firmware = commands.add_parser('firmware', help='Read binary words, chunks or decoder listings')
    actions = firmware.add_subparsers(dest='firmware_action', required=True)
    words = actions.add_parser('words', help='Decode a fully specified stored-word format')
    words.add_argument('input', type=Path)
    words.add_argument('--storage-bytes', type=int, required=True)
    words.add_argument('--payload-bits', type=int, required=True)
    words.add_argument('--byteorder', choices=['big','little'], required=True)
    words.add_argument('--signed', action='store_true')
    words.add_argument('--bit-offset', type=int, default=0)
    words.add_argument('--output', type=Path, required=True)
    chunks = actions.add_parser('chunks', help='List caller-described chunk boundaries and hashes')
    chunks.add_argument('input', type=Path)
    chunks.add_argument('--tag-bytes', type=int, default=4)
    chunks.add_argument('--length-bytes', type=int, default=4)
    chunks.add_argument('--byteorder', choices=['big','little'], default='big')
    chunks.add_argument('--alignment', type=int, default=1)
    chunks.add_argument('--start', type=lambda x:int(x,0), default=0)
    chunks.add_argument('--length-includes-header', action='store_true')
    chunks.add_argument('--output', type=Path, required=True)
    listing = actions.add_parser('disassemble', help='Use a registered processor decoder or raw-word listing')
    listing.add_argument('input', type=Path)
    listing.add_argument('--input-format', choices=['hex','binary'], default='hex')
    listing.add_argument('--backend', default='hex-words')
    listing.add_argument('--word-bits', type=int, default=8, help='Width for the raw-word backend')
    listing.add_argument('--address-step', type=int, default=1, help='Address stride for the raw-word backend')
    listing.add_argument('--base-address', type=lambda x:int(x,0), default=0)
    listing.add_argument('--storage-bytes', type=int)
    listing.add_argument('--byteorder', choices=['big','little'])
    listing.add_argument('--decoder', type=Path, help='Compiled driver executable for dsp56300')
    listing.add_argument('--backend-options', type=Path, help='JSON constructor options for a registered backend')
    listing.add_argument('--load-backends', action='store_true', help='Load installed dsp_lab.disassemblers entry points')
    listing.add_argument('--output', type=Path, required=True)


def run(args):
    """Write an explicit local report; never infer a chip or a device memory map."""
    if args.input.resolve() == args.output.resolve():
        raise ValueError('Output must not replace the input file')
    report = {'schema_version':1, 'dsp_lab':toolchain(),
              'input':{'path':str(args.input.resolve()),'sha256':sha256(args.input)}}
    if args.firmware_action == 'words':
        format = WordFormat(args.storage_bytes,args.payload_bits,args.byteorder,args.signed,args.bit_offset)
        values = decode_words(args.input.read_bytes(),format)
        report.update(format=asdict(format),word_count=len(values),words=values)
    elif args.firmware_action == 'chunks':
        spec = ChunkSpec(args.tag_bytes,args.length_bytes,args.byteorder,args.alignment,args.length_includes_header)
        report.update(spec=asdict(spec),chunks=[
            {'tag_hex':chunk.tag.hex(),'tag_display':chunk.tag.decode('ascii','replace'),
             'header_offset':chunk.header_offset,'payload_offset':chunk.payload_offset,
             'payload_bytes':len(chunk.payload),'sha256':hashlib.sha256(chunk.payload).hexdigest()}
            for chunk in iter_chunks(args.input.read_bytes(),spec=spec,start=args.start)])
    else:
        registry = BackendRegistry()
        registry.register('dsp56300',Dsp56300Backend)
        if args.load_backends:
            registry.load_entry_points()
        options = json.loads(args.backend_options.read_text()) if args.backend_options else {}
        if not isinstance(options,dict):
            raise ValueError('Backend options must be a JSON object')
        if args.backend == 'hex-words':
            options.update(word_bits=args.word_bits,address_step=args.address_step)
        elif args.backend == 'dsp56300':
            if args.decoder is None:
                raise ValueError('dsp56300 requires --decoder')
            options['executable'] = args.decoder
        backend = registry.create(args.backend,**options)
        if args.input_format == 'hex':
            values = read_hex_words(args.input.read_text(),word_bits=backend.architecture.word_bits)
        else:
            if args.byteorder is None:
                raise ValueError('Binary input requires an explicit --byteorder')
            width = args.storage_bytes or (backend.architecture.word_bits+7)//8
            values = decode_words(args.input.read_bytes(),WordFormat(width,backend.architecture.word_bits,args.byteorder))
        report.update(architecture=asdict(backend.architecture),instructions=[
            asdict(instruction) for instruction in disassemble(values,backend,base_address=args.base_address)])
    write_json(args.output,report)
    print(args.output)
