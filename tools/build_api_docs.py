#!/usr/bin/env python3
"""Generate public API Markdown/JSON and optional searchable HTML from docstrings.

Run from a source checkout after installing its analysis/midi extras. Generation
imports only DSP Lab's own modules; it never loads installed decoder entry points.
"""
import argparse
import html
import importlib
import inspect
import json
from pathlib import Path

from dsp_lab import __version__

MODULES = (
    'signals','metrics','quality','spectral','pitch','audio','pcm','midi','waveform','hosts','capture','archive','workspace',
    'hygiene','profiling','provenance','paths','tar_io','campaign','benchmark','inspection','terminal','browser','listening','images','cpp','cmsis','firmware.words',
    'firmware.containers','firmware.memory','firmware.traces','firmware.backends.base',
    'firmware.backends.command','firmware.backends.dsp56300','firmware.suite56',
)


def signature(value):
    try:
        return str(inspect.signature(value))
    except (ValueError,TypeError):
        return ''


def inventory():
    symbols=[]
    for name in MODULES:
        module=importlib.import_module('dsp_lab.'+name)
        for member,value in inspect.getmembers(module):
            if member.startswith('_') or member == 'main' or getattr(value,'__module__',None)!=module.__name__:
                continue
            if not (inspect.isfunction(value) or inspect.isclass(value)):
                continue
            record={'name':module.__name__+'.'+member,
                    'kind':'class' if inspect.isclass(value) else 'function',
                    'signature':signature(value),'doc':inspect.getdoc(value) or ''}
            if inspect.isclass(value):
                methods=[]
                for method,method_value in inspect.getmembers(value):
                    if (not method.startswith('_') and inspect.isfunction(method_value)
                            and getattr(method_value,'__module__',None)==module.__name__):
                        methods.append({'name':method,'signature':signature(method_value),
                                        'doc':inspect.getdoc(method_value) or ''})
                record['methods']=methods
            symbols.append(record)
    return {'package':'freqheads-dsp-lab','version':__version__,'symbols':symbols}


def render_markdown(index):
    lines=['# Generated Python API reference','',
           'Generated from public source signatures and docstrings. Start with [API recipes](API.md)',
           'for module selection, units, output schemas, and integration examples.','']
    for symbol in index['symbols']:
        lines += ['## '+symbol['name'],'','```python',symbol['name']+symbol['signature'],'```','',symbol['doc'],'']
        for method in symbol.get('methods',[]):
            lines += ['### '+symbol['name']+'.'+method['name'],'','```python',
                      method['name']+method['signature'],'```','',method['doc'],'']
    return '\n'.join(lines).rstrip()+'\n'


def render_html(index):
    articles=[]
    for symbol in index['symbols']:
        body='<h2>'+html.escape(symbol['name'])+'</h2><pre>'+html.escape(symbol['name']+symbol['signature'])+'</pre><p>'+html.escape(symbol['doc']).replace('\n','<br>')+'</p>'
        for method in symbol.get('methods',[]):
            body+='<h3>'+html.escape(method['name']+method['signature'])+'</h3><p>'+html.escape(method['doc']).replace('\n','<br>')+'</p>'
        articles.append('<article>'+body+'</article>')
    return '''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>DSP Lab API</title><style>body{font:16px/1.5 system-ui;max-width:1100px;margin:2rem auto;padding:0 1rem}input{width:95%;padding:.8rem}article{border-top:1px solid #ccc;padding:1rem 0}pre{white-space:pre-wrap;overflow-wrap:anywhere}h2,h3{overflow-wrap:anywhere}p{max-width:90ch}</style>
<h1>DSP Lab '''+html.escape(index['version'])+''' API</h1><label for="search">Filter symbols and documentation</label><input id="search" type="search" placeholder="Try WordReader, capture_effect, or band_energy_db">
'''+''.join(articles)+'''<script>document.querySelector('#search').addEventListener('input',e=>{const q=e.target.value.toLowerCase();document.querySelectorAll('article').forEach(a=>{a.hidden=!a.textContent.toLowerCase().includes(q)})})</script></html>'''


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output',type=Path,default=Path('build/api'))
    parser.add_argument('--html',action='store_true')
    parser.add_argument('--check',action='store_true',help='Verify Markdown/JSON are up to date without changing them')
    args=parser.parse_args();index=inventory()
    outputs={'reference.md':render_markdown(index),'api-index.json':json.dumps(index,indent=2)+'\n'}
    if args.html:outputs['index.html']=render_html(index)
    if args.check:
        stale=[name for name,data in outputs.items() if not (args.output/name).is_file() or (args.output/name).read_text()!=data]
        if stale:raise SystemExit('Regenerate stale API docs: '+', '.join(stale))
    else:
        args.output.mkdir(parents=True,exist_ok=True)
        for name,data in outputs.items():(args.output/name).write_text(data)
    print(f"{len(index['symbols'])} public symbols documented")


if __name__=='__main__':main()
