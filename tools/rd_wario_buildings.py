"""Reduce only the two white perimeter-building materials by one TEV gain step."""
MATERIALS = {'ws_NS_Door00', 'ws_NS_wind02'}

def adjust(data, prefix):
    if prefix != 'rd_dx_84_2':
        return
    found = set()
    for model in data['models']:
        for shape in model['shapes']:
            if shape['material'] not in MATERIALS:
                continue
            if (shape['flags'] >> 4) & 3 != 1:
                raise ValueError('Wario perimeter-building source gain changed')
            shape['flags'] &= ~(3 << 4)
            found.add(shape['material'])
    if found != MATERIALS:
        raise ValueError('Wario perimeter-building source materials changed')
