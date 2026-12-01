const mongoose = require('mongoose');

const AerogeradorSchema = new mongoose.Schema({
    id_placa: { type: String, required: true },
    torre: { type: Number, default: 0 },
    biruta: { type: Number, default: 0 },
    relativo: { type: Number, default: 0 },
    pa: { type: Number, default: 0 },
    potencia: { type: Number, default: 0 },
    timestamp: { type: Date, default: Date.now }
});

// Lembre-se de substituir "NOME_DA_TABELA_EXISTENTE" pelo nome real da sua coleção no MongoDB
const Aerogerador = mongoose.model("aerogerador", AerogeradorSchema, "NOME_DA_TABELA_EXISTENTE");

module.exports = Aerogerador;