"""Comprueba la consulta real del controlador sin modificar la base del usuario."""
import sqlite3
import re
from pathlib import Path
root=Path(__file__).resolve().parents[1]
source=(root/'controlador/Sistema.cpp').read_text(encoding='utf-8')
method=source.split('Fila Sistema::miNegocioReparto() const {',1)[1].split('Filas Sistema::directorio()',1)[0]
assert 'validarRepartidor();' in method and ',{id}' in method
query=''.join(re.findall(r'"([^"]+)"',method))
db=sqlite3.connect(':memory:')
db.executescript((root/'modelo/tablas.sql').read_text(encoding='utf-8'))
db.execute('PRAGMA foreign_keys=ON')
for i,name,lat,lon in [(1,'Tienda A',-15.84,-70.025),(2,'Tienda B',-15.81,-70.04)]:
    db.execute('INSERT INTO cuentas VALUES(?,?,?,?,?,?,?,?,?,?)',(i,'Vendedor',name,f'{i}@demo.pe',b's',b'c','900000000',f'Direccion {i}',lat,lon))
    db.execute('INSERT INTO negocios VALUES(?,?,?)',(i,name,'Comida'))
for i in (1,2,3,4,5):
    db.execute('INSERT INTO mensajeros(id,nombre,vehiculo,placa,lat,lon) VALUES(?,?,?,?,?,?)',(i,f'Mensajero {i}','Bici',f'PLACA{i}',-15.82,-70.03))
for values in [(1,1,1),(2,2,1),(3,1,0),(5,1,1)]:
    db.execute('INSERT INTO flota VALUES(?,?,?)',values)
assert db.execute(query,(1,)).fetchall()==[(1,'Tienda A','Comida','Direccion 1',-15.84,-70.025)]
assert db.execute(query,(2,)).fetchall()==[(2,'Tienda B','Comida','Direccion 2',-15.81,-70.04)]
assert db.execute(query,(3,)).fetchall()==[]
assert db.execute(query,(4,)).fetchall()==[]
assert db.execute(query,(5,)).fetchall()[0][0]==1
assert db.execute('SELECT COUNT(*) FROM pedidos').fetchone()[0]==0
print('OK: 5 escenarios (dos negocios, retirada, sin asignacion y alta nueva); sin pedidos.')
