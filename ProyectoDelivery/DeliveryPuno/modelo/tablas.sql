CREATE TABLE IF NOT EXISTS cuentas(
 id INTEGER PRIMARY KEY, rol TEXT NOT NULL CHECK(rol IN ('Cliente','Vendedor')),
 nombre TEXT NOT NULL, correo TEXT UNIQUE NOT NULL COLLATE NOCASE,
 sal BLOB NOT NULL, clave BLOB NOT NULL, telefono TEXT NOT NULL,
 direccion TEXT NOT NULL, lat REAL NOT NULL, lon REAL NOT NULL
);
CREATE TABLE IF NOT EXISTS negocios(
 id INTEGER PRIMARY KEY REFERENCES cuentas(id), nombre TEXT NOT NULL, tipo TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS mensajeros(
 id INTEGER PRIMARY KEY, nombre TEXT NOT NULL, vehiculo TEXT NOT NULL,
 placa TEXT UNIQUE NOT NULL COLLATE NOCASE, lat REAL NOT NULL, lon REAL NOT NULL,
 libre INTEGER NOT NULL DEFAULT 1 CHECK(libre IN (0,1))
);
CREATE TABLE IF NOT EXISTS productos(
 id INTEGER PRIMARY KEY, tienda INTEGER NOT NULL REFERENCES negocios(id),
 nombre TEXT NOT NULL COLLATE NOCASE, precio INTEGER NOT NULL CHECK(precio>0),
 stock INTEGER NOT NULL CHECK(stock>=-1), foto BLOB, UNIQUE(tienda,nombre)
);
CREATE TABLE IF NOT EXISTS pedidos(
 id INTEGER PRIMARY KEY, cliente INTEGER NOT NULL REFERENCES cuentas(id),
 tienda INTEGER NOT NULL REFERENCES negocios(id), mensajero INTEGER NOT NULL REFERENCES mensajeros(id),
 km REAL NOT NULL, envio INTEGER NOT NULL, total INTEGER NOT NULL,
 estado INTEGER DEFAULT 0 CHECK(estado BETWEEN 0 AND 3),
 fecha TEXT DEFAULT (datetime('now','localtime'))
);
CREATE TABLE IF NOT EXISTS detalle(
 pedido INTEGER REFERENCES pedidos(id), producto INTEGER REFERENCES productos(id),
 cantidad INTEGER NOT NULL CHECK(cantidad>0), precio INTEGER NOT NULL,
 PRIMARY KEY(pedido,producto)
);
CREATE TABLE IF NOT EXISTS historial(
 pedido INTEGER REFERENCES pedidos(id), estado INTEGER NOT NULL,
 fecha TEXT DEFAULT (datetime('now','localtime')), PRIMARY KEY(pedido,estado)
);
CREATE TABLE IF NOT EXISTS imagenes_negocio(
 negocio INTEGER PRIMARY KEY REFERENCES negocios(id), foto BLOB NOT NULL
);
CREATE TABLE IF NOT EXISTS recorridos(
 pedido INTEGER PRIMARY KEY REFERENCES pedidos(id), inicio INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS carritos(
 cliente INTEGER PRIMARY KEY REFERENCES cuentas(id), contenido BLOB NOT NULL
);
CREATE TABLE IF NOT EXISTS flota(
 mensajero INTEGER PRIMARY KEY REFERENCES mensajeros(id),
 negocio INTEGER NOT NULL REFERENCES negocios(id),
 activo INTEGER NOT NULL DEFAULT 1 CHECK(activo IN (0,1))
);
CREATE TABLE IF NOT EXISTS bajas_locales(
 negocio INTEGER REFERENCES negocios(id),
 mensajero INTEGER REFERENCES mensajeros(id),
 PRIMARY KEY(negocio,mensajero)
);

CREATE TABLE IF NOT EXISTS acceso_reparto(
 mensajero INTEGER PRIMARY KEY REFERENCES mensajeros(id),
 correo TEXT NOT NULL UNIQUE COLLATE NOCASE, sal BLOB NOT NULL, clave BLOB NOT NULL,
 actualizado TEXT DEFAULT (datetime('now','localtime'))
);
CREATE TABLE IF NOT EXISTS control_reparto(
 pedido INTEGER PRIMARY KEY REFERENCES pedidos(id), recogido TEXT, fin INTEGER
);

CREATE VIEW IF NOT EXISTS vista_entidades AS
SELECT c.id codigo, CASE WHEN c.rol='Vendedor' THEN 'Negocio' ELSE 'Cliente' END tipo,
coalesce(n.nombre,c.nombre) nombre,c.correo correo,c.telefono telefono,c.direccion direccion,
c.lat lat,c.lon lon,CASE WHEN n.id IS NULL THEN 'Cliente' ELSE n.tipo||' · '||c.nombre END detalle 
FROM cuentas c LEFT JOIN negocios n ON c.id=n.id UNION ALL 
SELECT m.id,'Mensajero',m.nombre,a.correo,'',coalesce(n.nombre,'Flota compartida'),m.lat,m.lon,
m.vehiculo||' · '||m.placa||' · '||CASE WHEN f.activo=0 THEN 'Retirado' WHEN a.mensajero IS NULL 
THEN 'Sin acceso' WHEN m.libre=1 THEN 'Libre' ELSE 'Ocupado' END FROM mensajeros m LEFT JOIN 
flota f ON f.mensajero=m.id LEFT JOIN acceso_reparto a ON a.mensajero=m.id 
LEFT JOIN negocios n ON n.id=f.negocio ORDER BY tipo,nombre;

CREATE VIEW IF NOT EXISTS vista_ordenes AS
SELECT p.*, c.nombre clienteNombre,n.nombre negocio,m.nombre chofer,c.direccion destino,
t.direccion origen,cr.recogido FROM pedidos p JOIN cuentas c ON p.cliente=c.id JOIN negocios n ON 
p.tienda=n.id JOIN cuentas t ON t.id=n.id JOIN mensajeros m ON m.id=p.mensajero 
LEFT JOIN control_reparto cr ON cr.pedido=p.id ORDER BY p.id DESC;

CREATE VIEW IF NOT EXISTS vista_transacciones AS
SELECT h.pedido,h.estado,h.fecha,n.nombre negocio,c.nombre cliente,m.nombre chofer 
FROM historial h JOIN pedidos p ON p.id=h.pedido JOIN cuentas c ON p.cliente=c.id 
JOIN negocios n ON n.id=p.tienda JOIN mensajeros m ON m.id=p.mensajero 
ORDER BY h.fecha DESC,h.pedido DESC,h.estado DESC;

