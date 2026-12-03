
-- SMARTDRY 2.0 - BANCO SQLITE

-- Criacao da tabela
CREATE TABLE IF NOT EXISTS leituras (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    data_hora TEXT DEFAULT (datetime('now','localtime')),
    temperatura REAL,
    umidade REAL,
    obstrucao REAL,
    botao INTEGER,
    rele INTEGER,
    pwm INTEGER,
    alarme INTEGER
);

-- Consulta 1: Ultimas 10 leituras
SELECT *
FROM leituras
ORDER BY id DESC
LIMIT 10;

-- Consulta 2: Resumo operacional
SELECT
    COUNT(*) AS total_leituras,
    ROUND(AVG(temperatura), 2) AS temperatura_media,
    MAX(temperatura) AS temperatura_maxima,
    ROUND(AVG(umidade), 2) AS umidade_media,
    MAX(obstrucao) AS obstrucao_maxima
FROM leituras;

-- Consulta 3: Condicoes criticas
SELECT *
FROM leituras
WHERE temperatura > 120
   OR obstrucao > 85
   OR alarme = 1
ORDER BY id DESC;
