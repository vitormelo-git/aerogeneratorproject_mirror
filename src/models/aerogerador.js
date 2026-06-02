const mongoose = require('mongoose');

const AerogeradorSchema = new mongoose.Schema({
    id_placa: { type: String, required: true },
    torre: { type: Number, default: 0 },
    biruta: { type: Number, default: 0 },
    relativo: { type: Number, default: 0 },
    pa: { type: Number, default: 0 },
    potencia: { type: Number, default: 0 },
    invertido: { type: Boolean, default: false },
    timestamp: { type: Date, default: Date.now }
});

// Substitua "NOME_DA_TABELA_EXISTENTE" pelo nome da tabela/coleção que já existe no seu banco
const Aerogerador = mongoose.model("Aerogerador", AerogeradorSchema, "NOME_DA_TABELA_EXISTENTE");

module.exports = Aerogerador;