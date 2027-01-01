#include "trades.h"

namespace vv {

static const Trade TRADES[] = {
    // to eat and to drink
    {"cafe", "café", "café", "pastelaria padaria snack bar coffee"},
    {"restaurant", "restaurant", "restaurante", "comer comida almoço jantar churrasqueira food eat lunch dinner"},
    {"fast_food", "restaurant", "restaurante", "comer comida hambúrguer fast food burger eat"},
    {"bar", "bar", "bar", "copos bebidas drinks"},
    {"tea", "tea room", "casa de chá", "gelados gelataria chocolate ice cream"},
    // shops
    {"supermarket", "supermarket", "supermercado", "hipermercado mercearia compras groceries shopping"},
    {"convenience", "grocery", "mercearia", "minimercado supermercado compras groceries"},
    {"greengrocer", "greengrocer", "frutaria", "fruta legumes mercearia fruit vegetables"},
    {"bakery", "bakery", "padaria", "pão bread"},
    {"pastry", "cake shop", "pastelaria", "bolos doces cakes"},
    {"butcher", "butcher", "talho", "carne meat"},
    {"variety_store", "variety store", "loja de variedades", "chineses bazar utilidades bazaar"},
    {"clothes", "clothes", "roupa", "vestuário moda pronto a vestir fashion"},
    {"shoes", "shoes", "sapataria", "calçado sapatos"},
    {"jewelry", "jeweller", "ourivesaria", "relojoaria ouro joias relógios gold watches"},
    {"optician", "optician", "ótica", "óculos oculista glasses"},
    {"florist", "florist", "florista", "flores flowers"},
    {"electronics", "appliances", "eletrodomésticos", "eletrónica televisões tv"},
    {"electrical", "appliances", "eletrodomésticos", "eletricidade iluminação lamps"},
    {"computer", "computers", "informática", "computadores"},
    {"hardware", "hardware", "ferragens", "drogaria ferramentas tools"},
    {"doityourself", "building materials", "materiais de construção", "bricolage diy"},
    {"paint", "paint", "tintas", "drogaria"},
    {"car_repair", "garage", "oficina", "mecânico automóvel carro pneus car repair tyres"},
    {"car_parts", "cars", "automóveis", "peças carro stand car parts"},
    {"motorcycle", "motorcycles", "motas", "motos oficina"},
    {"chemist", "chemist", "parafarmácia", "farmácia pharmacy"},
    {"hairdresser", "hairdresser", "cabeleireiro", "barbeiro barbearia cabelo barber"},
    {"beauty", "beauty", "estética", "beleza unhas"},
    {"pet_grooming", "pets", "animais", "cães gatos tosquia dogs"},
    {"electronics_repair", "repairs", "reparações", "eletrónica repair"},
    {"funeral_directors", "undertaker", "agência funerária", "funeral"},
    {"lottery", "betting shop", "apostas", "euromilhões totoloto raspadinhas jogos lottery"},
    {"books", "bookshop", "livraria", "livros papelaria books stationery"},
    {"deli", "regional food", "produtos regionais", "enchidos vinhos queijos azeite mercearia food wine"},
    {"baby_goods", "baby shop", "bebé e criança", "roupa brinquedos children toys"},
    {"insurance", "insurance", "seguros", "seguradora"},
    {"laboratory", "laboratory", "análises clínicas", "saúde sangue laboratório blood tests health"},
    {"energy", "energy", "energia", "eletricidade gás luz electricity gas"},
    {"mall", "arcade", "galeria comercial", "lojas centro comercial shops"},
    {"photo", "photographer", "fotografia", "fotógrafo fotos photos"},
    // services
    {"fuel", "fuel station", "posto de combustível",
     "bombas bomba gasolina gasóleo gasolineira abastecer petrol gas station"},
    {"car_wash", "car wash", "lavagem de carros", "lavar automóveis"},
    {"bank", "bank", "banco", "multibanco dinheiro caixa automática cash machine atm money"},
    {"atm", "cash machine", "multibanco", "caixa automática dinheiro levantar atm money"},
    {"pharmacy", "pharmacy", "farmácia", "medicamentos remédios chemist"},
    {"clinic", "health care", "saúde", "médico clínica consultas doctor health"},
    {"hospital", "hospital", "hospital", "saúde médico urgências health doctor"},
    {"veterinary", "vet", "veterinário", "animais cães gatos vet pets"},
    {"post_office", "post office", "correios", "ctt cartas encomendas mail parcels"},
    {"police", "police", "polícia", "gnr guarda nacional republicana"},
    {"fire_station", "fire station", "bombeiros", "quartel firemen"},
    {"courthouse", "courthouse", "tribunal", "justiça"},
    {"townhall", "town hall", "serviço público", "câmara junta município parish council"},
    {"government", "public service", "serviço público", "finanças segurança social impostos taxes"},
    {"social_facility", "social care", "apoio social", "lar idosos misericórdia care home"},
    {"bus_station", "bus station", "central de camionagem", "autocarros camionetas transportes bus"},
    {"library", "library", "biblioteca", "livros books"},
    {"school", "school", "escola", "ensino alunos colégio"},
    {"kindergarten", "kindergarten", "jardim de infância", "infantário creche escola nursery"},
    {"driving_school", "driving school", "escola de condução", "carta"},
    {"music_school", "music school", "escola de música", "academia"},
    {"study", "study centre", "centro de estudos", "explicações línguas inglês academia languages"},
    {"place_of_worship", "church or chapel", "igreja ou capela", "missa culto"},
    {"arts_centre", "arts centre", "centro cultural", "cultura teatro espetáculos theatre"},
    {"museum", "museum", "museu", "exposição exhibition"},
    {"events_venue", "events venue", "eventos", "casamentos festas quinta weddings"},
    {"hotel", "place to stay", "alojamento", "hotel dormir hostel sleep"},
    {"information", "tourist office", "posto de turismo", "informações turista tourism"},
    {"attraction", "sight", "ponto de interesse", "miradouro turismo"},
    {"fitness_centre", "gym", "ginásio", "fitness desporto"},
    {"beach", "river beach", "praia fluvial", "banhos nadar rio swimming"},
    {"swimming_pool", "swimming pool", "piscina", "piscinas natação nadar banhos lazer leisure swim"},
    {"pitch", "sports ground", "campo de jogos", "futebol desporto football"},
    {"cemetery", "cemetery", "cemitério", "campas"},
    {"artwork", "work of art", "obra de arte", "estátua escultura statue sculpture"},
    {"sports_hall", "sports hall", "desporto", "pavilhão ginásio"},
    {"newspaper", "newspaper", "jornal", "notícias news"},
    {"company", "company", "empresa", ""},
    {"industrial", "business park", "parque empresarial", "zona industrial fábricas factories"},
    {"association", "association", "associação", "coletividade"},
    {"telephone", "telephone", "telefone público", "cabine"},
};

const Trade* Trade::of(const std::string& key) {
    for (auto& t : TRADES)
        if (key == t.key) return &t;
    return nullptr;
}
const Trade* Trade::named(const std::string& plain) {
    static const char* const FIRST[][2] = {{"escola ", "school"},
                                           {"centro escolar", "school"},
                                           {"colegio ", "school"},
                                           {"jardim de infancia", "kindergarten"},
                                           {"igreja ", "place_of_worship"},
                                           {"capela ", "place_of_worship"},
                                           {"santuario ", "place_of_worship"},
                                           {"cemiterio ", "cemetery"},
                                           {"centro de artes", "arts_centre"},
                                           {"academia de musica", "music_school"},
                                           {"campo de futebol", "pitch"},
                                           {"campo da cruz", "pitch"},
                                           {"parque empresarial", "industrial"},
                                           {"praia fluvial", "beach"},
                                           {"piscinas ", "swimming_pool"},
                                           {"restaurante ", "restaurant"},
                                           {"santa casa", "social_facility"},
                                           {"bombeiros ", "fire_station"},
                                           {"hospital ", "hospital"},
                                           {"posto de turismo", "information"}};
    for (auto& f : FIRST)
        if (plain.rfind(f[0], 0) == 0) return of(std::string(f[1]));
    return nullptr;
}
const Trade* Trade::of(const Tags& t) {
    for (const char* k : {"shop", "amenity", "tourism", "office", "craft", "leisure"})
        if (const std::string& v = t.get(k); !v.empty())
            if (const Trade* found = of(v)) return found;
    return nullptr;
}

}  // namespace vv
