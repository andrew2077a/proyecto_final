#include "nivel.h"
#include "datos.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

Nivel::Nivel(ModoDificultad modo):dificultad(modo),rei(nullptr),tiempoTranscurrido(0),tiempoLimite(0){
    cargarParametrosComunes();
}

Nivel::~Nivel(){
    delete rei;
    for(auto e:entidades){
        delete e;
    }
    for(auto o:obstaculos){
        delete o;
    }
    for(auto i:items){
        delete i;
    }
}

// Toma las constantes de datos.h segun la dificultad y las valida
void Nivel::cargarParametrosComunes(){
    if(dificultad==ModoDificultad::NORMAL){
        comunes.anguloSalto=ParametrosComunes::ANGULO_SALTO;
        comunes.danioBase=ParametrosComunes::DANIO_BASE;
        comunes.gravedad=ParametrosComunes::GRAVEDAD;
        comunes.invulnerabilidad=ParametrosComunes::INVULNERABILIDAD;
        comunes.velocidadMecha=ParametrosComunes::VELOCIDAD_MECHA;
        comunes.velocidadSalto=ParametrosComunes::VELOCIDAD_SALTO;
        comunes.velocidadSoldado=ParametrosComunes::VELOCIDAD_SOLDADO;
        comunes.vidasRei=ParametrosComunes::VIDAS_REI;
    }
    else{
        comunes.anguloSalto=comunesDificil::ANGULO_SALTO;
        comunes.danioBase=comunesDificil::DANIO_BASE;
        comunes.gravedad=comunesDificil::GRAVEDAD;
        comunes.invulnerabilidad=comunesDificil::INVULNERABILIDAD;
        comunes.velocidadMecha=comunesDificil::VELOCIDAD_MECHA;
        comunes.velocidadSalto=comunesDificil::VELOCIDAD_SALTO;
        comunes.velocidadSoldado=comunesDificil::VELOCIDAD_SOLDADO;
        comunes.vidasRei=comunesDificil::VIDAS_REI;
    }
    validarParametros();
}

// Rechaza valores que romperian la fisica (el angulo debe quedar entre 0 y 90 grados)
void Nivel::validarParametros(){
    if(comunes.velocidadMecha<=0||comunes.velocidadSoldado<=0||comunes.velocidadSalto<=0){
        throw invalid_argument("Velocidades incorrectas");
    }
    if(comunes.vidasRei<=0||comunes.danioBase<=0||comunes.invulnerabilidad<=0){
        throw invalid_argument("Vidas, danio o invulnerabilidad incorrectos");
    }
    if(comunes.gravedad<=0||comunes.anguloSalto<=0||comunes.anguloSalto>=90){
        throw invalid_argument("Gravedad o angulo de salto incorrectos");
    }
}

void Nivel::agregarEntidad(Entidad* e){
    if(e!=nullptr){
        entidades.push_back(e);
    }
}

void Nivel::agregarObstaculo(Obstaculo* o){
    if(o!=nullptr){
        obstaculos.push_back(o);
    }
}

void Nivel::agregarItem(Item* i){
    if(i!=nullptr){
        items.push_back(i);
    }
}

// Cada objeto decide que hace al tocar a Rei (alTocarRei).
// Se registra el evento de daño comparando las vidas antes y despues,
// y el de item cuando el item se desactiva al ser recogido.
void Nivel::detectarColisiones(){
    // Caja de daño de Rei; su caja de movimiento sigue sirviendo para el suelo y los bloques.
    const bool soldado = rei->getTipoSprite() == TipoSprite::REI_SOLDADO;
    const double margenRei = soldado ? (rei->estaAgachada() ? 26.0 : 15.0) : 8.0;
    const double izquierdaRei = rei->getX() + margenRei;
    const double derechaRei = rei->getX() + rei->getAncho() - margenRei;
    const double arribaRei = rei->getY() + 3.0;
    const double abajoRei = rei->getY() + rei->getAlto() - 2.0;

    for(auto i: entidades){
        if(i->estaViva() && i->colisionaCon(*rei)){
            double anchoImpacto = 0.0;
            double altoImpacto = 0.0;
            switch(i->getTipoSprite()){
            case TipoSprite::CAMION:
                anchoImpacto = i->getAncho() - 24.0;
                altoImpacto = i->getAlto() - 12.0;
                break;
            case TipoSprite::PROYECTIL_MONSTRUO:
            case TipoSprite::ONDULATORIO:
                // El núcleo redondo se dibuja centrado y su tamaño depende del alto.
                anchoImpacto = altoImpacto = i->getAlto() * 0.60;
                break;
            case TipoSprite::PUA:
                // La púa gira. Esta caja pequeña cubre su centro en cualquier dirección.
                anchoImpacto = altoImpacto = i->getAlto() * 0.55;
                break;
            default:
                break;
            }

            if(anchoImpacto > 0.0){
                const double izquierda = i->getX() + (i->getAncho() - anchoImpacto) / 2.0;
                const double arriba = i->getY() + (i->getAlto() - altoImpacto) / 2.0;
                if(derechaRei <= izquierda || izquierdaRei >= izquierda + anchoImpacto ||
                   abajoRei <= arriba || arribaRei >= arriba + altoImpacto){
                    continue;
                }
            }

            int vidaAntes=rei->getVidas();
            i->alTocarRei(*rei,comunes.danioBase);
            if(rei->getVidas()<vidaAntes){
                RegistrarEvento(TipoEvento::REI_DANIO);
            }
        }
    }
    for(auto i: obstaculos){
        if(i->estaViva() && i->colisionaCon(*rei)){
            if(i->getTipoSprite() == TipoSprite::PUAS){
                // Cada copia de puas.png tiene cinco puntas con alturas distintas.
                constexpr double proporcionBaldosa = 484.0 / 398.0;
                constexpr double centros[] = {0.125, 0.306, 0.496, 0.684, 0.872};
                constexpr double alturas[] = {0.086, 0.330, 0.005, 0.277, 0.090};
                const int repeticiones = std::max(1, static_cast<int>(
                    std::lround(i->getAncho() / (i->getAlto() * proporcionBaldosa))));
                const double anchoBaldosa = i->getAncho() / repeticiones;
                const double base = i->getY() + i->getAlto() * 0.91;
                const double fondoContacto = std::min(abajoRei, base);
                bool tocaPua = false;
                if(arribaRei < base){
                    for(int baldosa = 0; baldosa < repeticiones && !tocaPua; ++baldosa){
                        for(int punta = 0; punta < 5; ++punta){
                            const double cima = i->getY() + alturas[punta] * i->getAlto();
                            if(fondoContacto <= cima + 3.0){
                                continue;
                            }
                            const double centro = i->getX() + (baldosa + centros[punta]) * anchoBaldosa;
                            const double mitadAncho = anchoBaldosa * 0.08 *
                                (fondoContacto - cima) / (base - cima);
                            if(derechaRei > centro - mitadAncho && izquierdaRei < centro + mitadAncho){
                                tocaPua = true;
                                break;
                            }
                        }
                    }
                }
                if(!tocaPua){
                    continue;
                }
            }

            int vidaAntes=rei->getVidas();
            i->alTocarRei(*rei,comunes.danioBase);
            if(rei->getVidas()<vidaAntes){
                RegistrarEvento(TipoEvento::REI_DANIO);
            }
        }
    }
    for(auto i: items){
        if(i->estaViva() && i->colisionaCon(*rei)){
            i->alTocarRei(*rei,comunes.danioBase);
            if(!i->estaViva()){
                RegistrarEvento(TipoEvento::ITEM);
            }
        }
    }
}

// Borra las entidades e items inactivos. Los obstaculos son permanentes.
void Nivel::eliminarInactivos(){
    for(size_t k=0;k<entidades.size();){
        if(!entidades[k]->estaViva()){
            delete entidades[k];
            entidades.erase(entidades.begin()+k);
        }
        else{
            k++;
        }
    }
    for(size_t k=0;k<items.size();){
        if(!items[k]->estaViva()){
            delete items[k];
            items.erase(items.begin()+k);
        }
        else{
            k++;
        }
    }
}

void Nivel::actualizarTemporizador(double dt){
    this->tiempoTranscurrido+=dt;
}

// -1 si el nivel no tiene limite; 0 cuando se acabo el tiempo
double Nivel::TiempoRestante(){
    if(this->tiempoLimite==0){
        return -1;
    }
    double restante=this->tiempoLimite-this->tiempoTranscurrido;
    if(restante<0){
        return 0;
    }
    return restante;
}

void Nivel::RegistrarEvento(TipoEvento tipo){
    eventos.push_back(tipo);
}

// Entrega los eventos pendientes y vacia la cola
vector<TipoEvento> Nivel::tomarEventos(){
    vector<TipoEvento> newEvent=eventos;
    eventos.clear();
    return newEvent;
}

// Todo lo que la vista debe dibujar
vector<Entidad*> Nivel::obtenerEntidadesDibujables() {
    vector<Entidad*> dibujas;
    dibujas.reserve(entidades.size() + obstaculos.size() + items.size() + 1);
    if (rei != nullptr) {
        dibujas.push_back(rei);
    }
    dibujas.insert(dibujas.end(), entidades.begin(), entidades.end());
    dibujas.insert(dibujas.end(), obstaculos.begin(), obstaculos.end());
    dibujas.insert(dibujas.end(), items.begin(), items.end());

    return dibujas;
}

double Nivel::getCamaraX(){
    return 0;
}

double Nivel::getVidaJefeRelativa(){
    return -1;
}

Rei* Nivel::getRei(){
    return this->rei;
}

ModoDificultad Nivel::getDificultad(){
    return this->dificultad;
}

const ParamsComunes& Nivel::getComunes(){
    return comunes;
}
