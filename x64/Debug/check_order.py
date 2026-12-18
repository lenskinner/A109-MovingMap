import json
with open('procedures.json', 'r') as f:
    d = json.load(f)
for w in d['airports']['EGFF']['APPCH']['R30']['RW30']:
    print(w[2])
