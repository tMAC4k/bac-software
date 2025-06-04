import cbor

data = {
    't': 82820,
    'la': 46.9364,
    'lo': 12.1420,
    'al': 540.7,
}

binary = cbor.dumps(data)

print("CBOR length:", len(binary))
print("CBOR encoded:", binary)

decoded = cbor.loads(binary)
print(decoded)