// SPDX-License-Identifier: GPL-3.0-only
// Dry engine output, before the stock amplitude envelope, velocity and mixer.
#include "../engine.cpp"
#include <opxy/ui/AudioSnapshot.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
using opxy::i32;
using opxy::u32;
using Signal = std::vector<i32>;
const double rate=44100., tau=6.283185307179586, c2=65.406391325;
const i32 maximum=1073741824;
const int frames=opxy::block_frames;
void check(bool pass,const char* why) { if (!pass) { std::fprintf(stderr,"FAIL: %s\n",why); std::exit(1); } }
i32 word(double x) { return static_cast<i32>(std::llround(x*2147483647.)); }
u32 pitch(double hz) { return static_cast<u32>(std::llround(hz*4294967296./rate)); }
struct Patch {
    // Open filter, unmodulated saw, Gate. Grouped by the four control layers.
    i32 p[16]={
        word(1),0,0,0,           // cutoff, reso, env amt, noise
        0,0,word(.63),0,         // width, pulse, saw, sub
        0,word(.24),0,word(.18), // attack, decay, sustain, release
        word(1./6),0,word(.25),0,  // mode, key track, VCA, portamento
    };
    void set(unsigned i,double x) { p[i]=word(x); }
};
struct Note {
    onezeroone::Voice voice{};
    onezeroone::Shared shared{};
    u32 steps[frames];
    u32 track=0, frame=0;
    explicit Note(double hz,bool alternating=false) {
        onezeroone::initialize(voice,shared,5);
        for (int i=0;i<frames;++i) steps[i]=pitch(hz*(alternating?(i<frames/2?.5:1.5):1.));
        start();
    }
    void start() { onezeroone::start(voice,shared,5); }
    void release() { onezeroone::release(voice,shared,5); }
    void destroy() { onezeroone::destroy(voice,shared,5); }
    void block(const Patch& p,i32* out) {
        onezeroone::render(voice,shared,5,out,p.p,steps,
            opxy::AudioContext(track,nullptr,0,nullptr,nullptr,nullptr,frame,true));
        ++frame;
        for (int i=0;i<frames;++i) check(out[i]>=-maximum && out[i]<=maximum,"output above half-scale Q31");
    }
};
Signal render(const Patch& p,double hz,int blocks=400,int off=-1,bool alternating=false) {
    Note note(hz,alternating);
    Signal out(frames*blocks);
    for (int b=0;b<blocks;++b) {
        if (b==off) note.release();
        note.block(p,out.data()+frames*b);
    }
    return out;
}
struct Player {
    onezeroone::Voice voice{};
    onezeroone::Shared* shared;
    u32 owner, track;
    u32 steps[frames];
    explicit Player(onezeroone::Shared& s,u32 id,u32 trk,double hz)
        : shared(&s),owner(id),track(trk) {
        onezeroone::initialize(voice,s,owner);
        setPitch(hz);
        start();
    }
    void setPitch(double hz) { for (int i=0;i<frames;++i) steps[i]=pitch(hz); }
    void start() { onezeroone::start(voice,*shared,owner); }
    void release() { onezeroone::release(voice,*shared,owner); }
    void destroy() { onezeroone::destroy(voice,*shared,owner); }
    void block(const Patch& p,u32 frame,i32* out,u32 contextTrack=~0u,bool valid=true) {
        const u32 trk=contextTrack==~0u?track:contextTrack;
        onezeroone::render(voice,*shared,owner,out,p.p,steps,
            opxy::AudioContext(trk,nullptr,0,nullptr,nullptr,nullptr,frame,valid));
        for (int i=0;i<frames;++i) check(out[i]>=-maximum && out[i]<=maximum,"output above half-scale Q31");
    }
};
u32 phaseTravel(Player& v,const Patch& p,u32 frame,i32* out,u32 contextTrack=~0u,bool valid=true) {
    const u32 before=v.voice.phase;
    v.block(p,frame,out,contextTrack,valid);
    return v.voice.phase-before;
}
// Coherent Hann-window component amplitude, in full-scale units. Validate
// both the detection and a nearby rejected frequency with a known clean sine.
double line(const Signal& x,double f,int start,int count) {
    check(start>=0 && count>1 && start<=static_cast<int>(x.size())-count,
          "tone measurement window outside rendered audio");
    double re=0.,im=0.;const double phase=tau*f/rate;
    for (int j=0;j<count;++j) {
        const double s=x[start+j]/2147483648.*(1.-std::cos(tau*j/(count-1)));
        re+=s*std::cos(phase*j);im+=s*std::sin(phase*j);
    }
    return 2.*std::hypot(re,im)/(count-1);
}
double steady(const Signal& x,double f) {return line(x,f,4096,static_cast<int>(x.size())-4096);}
double db(double a,double b) {return 20.*std::log10(std::max(a,1e-14)/std::max(b,1e-14));}
void sources() {
    Signal known(8192);for (unsigned j=0;j<known.size();++j) known[j]=static_cast<i32>(.2*2147483648.*std::sin(tau*440*j/rate));
    check(std::abs(line(known,440,0,8192)-.2)<.0001 && line(known,550,0,8192)<.0001,"tone meter ground truth");
    Patch p;const Signal saw=render(p,440);double freq=0.,top=0.;
    for (int j=-20;j<=20;++j) {double f=440.+j*.25,a=steady(saw,f);if(a>top){top=a;freq=f;}}
    check(top>.04 && std::abs(1200.*std::log2(freq/440.))<5,"A4 pitch error over five cents");
    const Signal changing=render(p,440,400,-1,true);
    check(steady(changing,440)>.04 && steady(changing,440)>10.*std::max(steady(changing,220),steady(changing,660)),"within-block pitch increments not followed");
    p.set(6,0);p.set(7,.5);double ratio[3];
    for (int i=0;i<3;++i) {
        p.set(12,(i+.5)/3.);const Signal sub=render(p,440);const double f=i?110.:220.;
        const double h=steady(sub,f);check(h>.13 && steady(sub,f*.5)<h*.05,"incorrect sub octave");
        if (i==0) check(steady(sub,110)<h*.05,"minus-one sub has a lower fundamental");
        ratio[i]=db(steady(sub,2*f),h);
    }
    check(ratio[0]<-24 && ratio[1]<-24 && ratio[2]>-8 && ratio[2]<0,"minus-two narrow pulse must retain even harmonics absent from squares");
    std::printf("A4 %.2f Hz; sub fundamentals 220/110/110 Hz, H2/H1 %.1f/%.1f/%.1f dB\n",freq,ratio[0],ratio[1],ratio[2]);
}
// Wide reference: unwrap the endpoint, then place each discontinuity at its
// exact fraction of the interval. Keep the two BLEP taps on adjacent samples.
struct ReferenceSaw {
    static const long long turn=1LL<<32;
    long long phase;
    i32 pending;
    explicit ReferenceSaw(u32 initial):phase(initial),pending(i32(initial>>16)-32768) {}
    i32 advance(long long motion) {
        const long long end=phase+motion;
        const long long wraps=(end+turn)/turn-1;
        phase=end-wraps*turn;
        i32 previous=pending;
        pending=i32(phase/65536)-32768;
        for (int k=0;k<std::abs(wraps);++k) {
            const long long crossing=wraps<0?0:(k+1)*turn;
            const long long t=std::min(32767LL,std::abs(end-crossing)*32768/std::abs(motion));
            const long long u=32767-t;
            const int sign=wraps<0?1:-1;
            previous+=sign*i32(t*t/32768);
            pending-=sign*i32(u*u/32768);
        }
        return previous;
    }
};

void widthBoundary(u32 shifted,u32 step,int from,int to,bool muted=false) {
    Patch p; p.set(6,0); p.set(5,1);
    Note note(0); i32 out[frames];
    const u32 phase=shifted-(0x80000000u-from*58928u);
    // Settle Gate and the one-sample delay at a known phase. A muted block
    // must also update the Width used when the pulse comes back.
    p.p[4]=(muted?to:from)<<16; note.steps[0]=phase; note.block(p,out);
    p.p[4]=from<<16; p.set(5,muted?0:1); note.steps[0]=0; note.block(p,out);

    ReferenceSaw carrier(phase), offset(shifted);
    auto a=note.voice.resonant,b=note.voice.plain;
    // The filter and gain are steady. Exercise the real render path against
    // the oracle through those same two filter stages, including both taps.
    p.p[4]=to<<16; p.set(5,1);
    std::fill(note.steps,note.steps+frames,0x04000000u);
    note.steps[0]=step; note.block(p,out);
    for (int i=0;i<frames;++i) {
        const long long move=note.steps[i]+(i?0LL:(from-to)*58928LL);
        // Unmuting ramps the pulse gain across this block. Scale each saw
        // product separately, with full static gain keeping the old output.
        const i32 gain64=muted?127*(i+1):127*frames;
        const i32 dry=(((gain64*carrier.advance(note.steps[i]))>>6)
                      -((gain64*offset.advance(move))>>6))>>7;
        const i32 lp=onezeroone::dsp::lowpass(a,note.voice.first,std::max(-65535,std::min(65535,dry)));
        const i32 y=onezeroone::dsp::lowpass(b,note.voice.second,lp);
        const i32 expected=std::max(-65536,std::min(65535,y))*16384;
        if (out[i]!=expected) {
            std::fprintf(stderr,"Width %d -> %d, shifted %u, step %u, frame %d: %d != %d\n",
                         from,to,shifted,step,i,out[i],expected);
            check(false,"pulse edge disagrees with unwrapped phase");
        }
    }
}
void widthEdges() {
    const u32 step=1024u*58928u;
    widthBoundary(step/4,step,8192,8192);       // fixed Width
    widthBoundary(step/4,step,8192,8704);       // +1/4 -> +3/4 step, no wrap
    widthBoundary(0u-step/4,step,8192,7680);    // forward, beyond the pitch-only window
    widthBoundary(step/4,step,8192,10240);      // reverse
    widthBoundary(step/4,step,8192,10240,true);
    widthBoundary(0,step,8192,9216);            // stationary
    widthBoundary(1,step-1,8192,9216);          // land at zero from above
    widthBoundary(0,step-1,8192,9216);          // leave zero backwards
    widthBoundary(0xffffffffu,step+1,8192,9216); // land at zero from below
    widthBoundary(0xc0000000u,0xffff8000u,32767,0); // two forward crossings
}
// An isolated bipolar pulse is positive during its high phase. Measure over
// eight C2 periods so an incomplete cycle cannot look like width movement.
double duty(const Signal& x,int center,int window) {
    const auto first=x.begin()+center-window/2;
    return std::count_if(first,first+window,[](i32 s){ return s>0; })/double(window);
}
void width() {
    const int window=static_cast<int>(std::lround(8*rate/c2)), cycle=320, blocks=3*cycle+64;
    Patch p; p.set(6,0); p.set(5,.8); p.set(8,.32); p.set(9,.15); p.set(10,.35);
    for (double mode : {.25,.75}) {
        p.set(14,mode); p.set(4,.55);
        const Signal fixed=render(p,c2,blocks);
        double lo=1.,hi=0.;
        for (int mid=window;mid+window<int(fixed.size());mid+=frames*11) {
            const double d=duty(fixed,mid,window);
            lo=std::min(lo,d); hi=std::max(hi,d);
        }
        check(lo>.24 && hi<.27 && hi-lo<.005,"stationary Width moved with the envelope or an internal oscillator");

        // The host drives the ordinary knob once per block on one held note.
        // No workbench or stock modulation source is simulated by the engine.
        Note note(c2); Signal moving(frames*blocks);
        for (int b=0;b<blocks;++b) {
            const int pos=b%cycle;
            p.set(4,2.*std::min(pos,cycle-pos)/cycle);
            note.block(p,moving.data()+b*frames);
        }
        for (int n=0;n<3;++n) {
            const int narrow=(n*cycle+cycle/2)*frames, wide=(n+1)*cycle*frames;
            check(duty(moving,narrow,window)<.15 && duty(moving,wide,window)>.41,"normal Width did not drive pulse duty on the held C2");
            const double h1=line(moving,c2,narrow-window/2,window);
            check(h1>.012 && line(moving,2*c2,narrow-window/2,window)>.8*h1
                  && line(moving,2*c2,wide-window/2,window)<.2*line(moving,c2,wide-window/2,window),
                  "external Width sweep did not change the audible harmonic balance");
        }
        std::printf("%s C2 pulse: fixed duty %.3f..%.3f; external sweep %.3f..%.3f\n",
                    mode<.5?"Gate":"Env",lo,hi,duty(moving,cycle/2*frames,window),duty(moving,cycle*frames,window));
    }
}
void envelope_and_tracking() {
    Patch p;p.set(0,.61);p.set(1,.22);p.set(2,.58);p.set(10,.05);p.set(9,.04);
    const Signal short_note=render(p,c2,400,200);p.set(9,.35);const Signal long_note=render(p,c2,400,200);
    const double a=line(short_note,4*c2,4410,2000),b=line(long_note,4*c2,4410,2000);
    check(b>.007 && db(b,a)>14,"longer filter decay should preserve the bass note's upper harmonics");
    p.set(14,.75);p.set(9,.70);p.set(10,.66);p.set(11,.14);const Signal short_tail=render(p,c2,500,130);
    p.set(11,.82);const Signal long_tail=render(p,c2,500,130);
    // Normalize to each tail's fundamental: amp release alone is not filter movement.
    const double shortFund=line(short_tail,c2,15000,3500),longFund=line(long_tail,c2,15000,3500);
    check(shortFund>.00001 && longFund>.001,"missing C2 release energy for filter comparison");
    const double release=db(line(long_tail,4*c2,15000,3500)/longFund,line(short_tail,4*c2,15000,3500)/shortFund);
    check(release>12 && std::equal(short_tail.begin(),short_tail.begin()+64*130,long_tail.begin()),"filter release should act only after the gate closes");
    p=Patch();p.set(0,.825);const Signal low0=render(p,130.81278),high0=render(p,523.25113);
    p.set(13,1);const Signal low1=render(p,130.81278),high1=render(p,523.25113);
    check(db(steady(low1,4*130.81278),steady(low0,4*130.81278))<-6 && db(steady(high1,4*523.25113),steady(high0,4*523.25113))>6,"key tracking must darken below middle C and brighten above it");
    std::printf("Long/short decay at C2 H4 %+.1f dB; long/short filter release %+.1f dB\n",db(b,a),release);
}
void filtered_saw_peak() {
    // Measure each patch after the initial transient.
    Patch p; p.set(0,.82); p.set(1,1); p.set(6,1); p.set(13,.75);
    const Signal resonant=render(p,c2);
    const double ratio=db(steady(resonant,3*c2),steady(resonant,c2));
    check(ratio>-2,"resonant C2 third harmonic lost relative to fundamental");

    // Keep resonance at maximum when adding the sub oscillator.
    p.set(0,.84); p.set(7,.55); p.set(13,0);
    const Signal pcm=render(p,c2);
    i32 peak=0;
    for (const i32 s:pcm) peak=std::max(peak,std::abs(s));
    const double bass=steady(pcm,c2/2);
    check(peak<maximum,"full saw plus sub reached half-scale PCM limit");
    check(bass>.05,"filtered saw plus sub bass lost meaningful amplitude");
    std::printf("Resonant C2 H3/H1 %+.2f dB; saw+sub peak %d/%d, bass %.3f\n",ratio,peak,maximum,bass);
}
void resonance() {
    Patch p;p.set(6,.32);int winners[2]={};
    for (int c=0;c<2;++c) {
        p.set(0,c?.89:.83);p.set(1,0);const Signal flat=render(p,c2);p.set(1,.93);const Signal resonant=render(p,c2);
        double best=0.;for (int h=2;h<=42;++h) {
            // Compensate the exciting saw's 1/h roll-off; do not identify
            // a peak by dividing by a vanishing stop-band reference.
            const double level=h*line(resonant,h*c2,7200,7200);
            if(level>best){best=level;winners[c]=h;}
        }
        const double hz=winners[c]*c2,boost=db(line(resonant,hz,7200,7200),line(flat,hz,7200,7200));
        check(best>.06 && boost>12,"resonant cutoff did not create a distinct peak");
        std::printf("Resonant saw: %.0f Hz peak, %+.1f dB over resonance off\n",hz,boost);
    }
    check(winners[1]>2*winners[0],"raising cutoff did not move the resonance up");
}
void cutoff_motion() {
    // A5 crosses the filter knee around the 108/128 cutoff bucket. With zero
    // resonance, all four positions below collapse to CC 108 in the old table.
    const double hz=880.;
    const double lowCut=(108.+.125)/128., highCut=(108.+.875)/128.;
    Patch p;
    const double positions[]={lowCut,(108.+.375)/128.,(108.+.625)/128.,highCut};
    double level[4];
    for (int i=0;i<4;++i) {
        p.set(0,positions[i]);
        level[i]=steady(render(p,hz,160),hz);
        if (i) check(level[i]>level[i-1],"sub-CC cutoff positions in one bucket must brighten monotonically");
    }
    const double spread=db(level[3],level[0]);
    check(spread>.5,"sub-CC cutoff sweep at zero resonance must have meaningful spread");

    // Step both ways on a sustained note. Compare phase-matched windows
    // during travel (20–40 ms) and after settling (130–150 ms).
    constexpr int phaseBlocks=120, blocks=3*phaseBlocks;
    p.set(0,lowCut); const Signal low=render(p,hz,blocks);
    p.set(0,highCut); const Signal high=render(p,hz,blocks);
    Signal moving(blocks*frames);
    Note note(hz);
    for (int b=0;b<blocks;++b) {
        p.set(0,b/phaseBlocks==1?highCut:lowCut);
        note.block(p,moving.data()+b*frames);
    }
    auto transition=[&](int block,const Signal& from,const Signal& to) {
        const int start=block*frames;
        auto levelAt=[&](const Signal& x,int ms) {
            return line(x,hz,start+static_cast<int>(rate*ms/1000),static_cast<int>(rate*.02));
        };
        const double initial=levelAt(from,20), target=levelAt(to,20);
        const double progress=(levelAt(moving,20)-initial)/(target-initial);
        check(progress>.15 && progress<.85,"held cutoff jumped or stalled");
        check(std::abs(db(levelAt(moving,130),levelAt(to,130)))<.1,"held cutoff did not settle");
    };
    transition(phaseBlocks,low,high);
    transition(2*phaseBlocks,high,low);
}
// With Env Amt zero the paired render has the exact same oscillator and
// filter signal. Measure only the gain, independent of the C2 phase.
double gainAgainst(const Signal& x,const Signal& held,int start,int count) {
    double dot=0.,power=0.;
    for (int i=start;i<start+count;++i) { const double s=held[i]; dot+=s*x[i]; power+=s*s; }
    check(power>0.,"silent reference for VCA measurement");
    return dot/power;
}
bool smoothTransition(const Signal& x,const Signal& held,int start,int count,bool opening) {
    double previous=0.; int between=0,last=start-1;
    for (int i=start;i<start+count;++i) {
        if (!held[i]) continue;
        const double gain=x[i]/double(held[i]),progress=opening?gain:1.-gain;
        if (progress<previous-.0001 || progress>1.0001 || progress-previous>.04*(i-last)) return false;
        if (progress>.05 && progress<.95) ++between;
        previous=progress; last=i;
    }
    return previous>.999 && between>=20;
}
bool silent(i32 x) { return x==0; }
void vca() {
    Signal flat(128,-1000000),step(128),ramp(128);
    for (int i=0;i<128;++i) { step[i]=i<32?flat[i]:0; ramp[i]=flat[i]*(127-i)/127; }
    check(!smoothTransition(step,flat,0,128,false) && smoothTransition(ramp,flat,0,128,false),"fade meter must reject a hard mute and resolve a known ramp");

    Patch p; p.set(6,0); p.set(5,.65); p.set(4,.5);
    p.set(8,.25); p.set(9,.10); p.set(10,.12); p.set(11,.16);
    const int blocks=820,off=360,stop=off*frames;
    const Signal held=render(p,c2,blocks),gate=render(p,c2,blocks,off);
    Patch other=p; other.set(8,0); other.set(9,.9); other.set(10,1);
    const Signal otherGate=render(other,c2,220);
    check(std::equal(otherGate.begin(),otherGate.end(),held.begin()),"filter ADSR changed dry Gate loudness with Env Amt zero");
    check(std::equal(held.begin(),held.begin()+stop,gate.begin()) && smoothTransition(gate,held,stop,441,false)
          && std::all_of(gate.begin()+stop+441,gate.end(),silent),"Gate must taper on note-off and stay silent within 10 ms");

    p.set(14,.75);
    const Signal env=render(p,c2,blocks,off);
    const double early=gainAgainst(env,held,441,256),peak=gainAgainst(env,held,6850,256);
    const double sustain=gainAgainst(env,held,19000,512),tail=gainAgainst(env,held,stop+2205,256);
    check(early>.03 && early<.25*peak && peak>.85 && sustain>.12 && sustain<.45*peak,"Env mode did not attack, decay and sustain at the programmed levels");
    check(tail>.15*sustain && tail<.8*sustain && std::all_of(env.begin()+stop+26460,env.end(),silent),"Env release did not decay from sustain to silence");
    other=p; other.set(11,0);
    const Signal fast=render(other,c2,blocks,off);
    check(std::equal(fast.begin(),fast.begin()+stop,env.begin()) && gainAgainst(fast,held,stop+2205,256)<.1*tail,
          "Release must control the Env amplitude tail, not the held note");

    const int window=static_cast<int>(std::lround(6*rate/c2));
    const double heldLevel=line(held,c2,1024,window);
    check(heldLevel>.04 && std::abs(db(line(held,c2,19000,window),heldLevel))<.1
          && std::abs(db(line(held,c2,int(held.size())-window,window),heldLevel))<.1,"held Gate level drifted with the filter wide open");
    other=p; other.set(8,0);
    const Signal fastAttack=render(other,c2,24);
    other=p; other.set(9,.70);
    const Signal slowDecay=render(other,c2,320);
    other=p; other.set(10,.72);
    const Signal highSustain=render(other,c2,320);
    check(gainAgainst(fastAttack,held,441,256)>3.5*early && gainAgainst(slowDecay,held,19000,512)>2.5*sustain
          && gainAgainst(highSustain,held,19000,512)>.70,"filter Attack, Decay and Sustain must each change Env loudness");

    other=p; other.p[14]=0x3fffffff;
    const Signal lower=render(other,c2,16);
    other.p[14]=0x40000000;
    const Signal upper=render(other,c2,16);
    check(std::equal(lower.begin(),lower.end(),held.begin()) && std::equal(upper.begin(),upper.end(),env.begin()),"VCA selector must split Q31 into lower Gate and upper Env");

    // While held in Gate, let the filter ADSR decay all the way to zero.
    // Switching to Env must use that existing level, not restart an attack.
    p.set(8,0); p.set(9,0); p.set(10,0);
    const int close=110*frames,open=130*frames;
    Signal live(open+8*frames); Note note(c2);
    for (int i=0;i<int(live.size());i+=frames) {
        p.set(14,i>=close && i<open?.75:.25); note.block(p,live.data()+i);
    }
    check(smoothTransition(live,held,close,256,false) && std::all_of(live.begin()+close+256,live.begin()+open,silent),
          "switching from Gate to an exhausted Env must fade to silence without retriggering");
    check(smoothTransition(live,held,open,256,true) && std::equal(live.begin()+open+256,live.end(),held.begin()+open+256),
          "switching back to Gate must reopen smoothly to full dry level");
    std::printf("C2 Env/dry gain: attack %.3f, crest %.3f, sustain %.3f, 50 ms after release %.3f\n",early,peak,sustain,tail);
}
void glide() {
    Patch p; p.set(15,.75);
    Note note(220);
    i32 out[frames];
    note.block(p,out);
    const u32 before=note.voice.phase;
    std::fill_n(note.steps,frames,pitch(440));
    note.block(p,out);
    const u32 travel=note.voice.phase-before;
    check(travel>pitch(220)*frames && travel<pitch(230)*frames,"held octave should start near the old pitch");
    note.release(); note.block(p,out);
    note.start(); note.block(p,out);
    check(note.voice.phase==pitch(440)*frames,"new attack inherited glide from the release tail");
    p.set(15,0);
    std::fill_n(note.steps,frames,pitch(220));
    const u32 old=note.voice.phase;
    note.block(p,out);
    check(note.voice.phase-old==pitch(220)*frames,"Porta zero did not bypass the glide");
}
void lifecycle() {
    Patch p; Note note(c2);
    i32 out[frames]; double peak=0.;
    for (unsigned b=0;b<700;++b) {
        p.set(0,(b%127)/126.);p.set(1,1);p.set(2,b%2);p.set(4,1);p.set(5,1);p.set(6,.9);p.set(7,1);
        p.set(12,((b/16)%3+.5)/3.);p.set(3,.7);p.set(14,(b/11)%2?.75:.25);p.set(13,1);
        if (b%91==80) note.release();
        if (b%91==0) note.start();
        for (int i=0;i<frames;++i) note.steps[i]=(b%6==0 ? 1u+(b+i)*123u : pitch(i<32?c2:6000.));
        note.block(p,out);
        for (i32 x:out) peak=std::max(peak,std::abs(x/2147483648.));
    }
    check(peak>.1,"stress stimulus silent"); note.destroy(); note.block(p,out);
    check(std::all_of(out,out+frames,silent),"destroy left a sounding voice");
    p=Patch(); p.set(10,.7); p.set(11,.8);
    for (double mode : {.25,.75}) {
        p.set(14,mode); Note reused(440);
        for (int b=0;b<20;++b) reused.block(p,out);
        reused.release(); reused.block(p,out);
        check(!std::all_of(out,out+frames,silent),"missing tail for active retrigger check");
        reused.start();
        const Signal fresh=render(p,440,4);
        for (int b=0;b<4;++b) {
            reused.block(p,out);
            check(std::equal(out,out+frames,fresh.begin()+b*frames),"retrigger inherited an old gain, phase or filter tail");
        }
        reused.destroy(); reused.release(); reused.block(p,out);
        check(std::all_of(out,out+frames,silent),"release revived a destroyed voice");
        reused.start(); reused.block(p,out);
        check(std::equal(out,out+frames,fresh.begin()),"restarting a destroyed voice did not restore its attack");
    }
    std::printf("Peak sweep %.6f FS; destroyed voice silent; clean retrigger\n",peak);
}
void shared_glide() {
    Patch p; p.set(15,.75);
    i32 out[frames], aOut[frames], bOut[frames];

    // Staggered overlap on one track: the new voice slides from the held one.
    {
        onezeroone::Shared s{};
        Player a(s,1,0,220);
        check(phaseTravel(a,p,0,out)==pitch(220)*frames,"first held voice must start at pitch");
        check(phaseTravel(a,p,1,out)==pitch(220)*frames,"held voice drifted without a pitch change");
        Player b(s,2,0,440);
        const u32 tb=phaseTravel(b,p,2,bOut);
        check(tb>pitch(220)*frames && tb<pitch(230)*frames,"new Poly voice must glide from a held voice on its track");
        check(phaseTravel(a,p,2,aOut)==pitch(220)*frames,"held voice must stay put while another voice glides");
        onezeroone::Shared solo{};
        Player control(solo,1,0,220);
        phaseTravel(control,p,0,out);
        phaseTravel(control,p,1,out);
        check(phaseTravel(control,p,2,out)==pitch(220)*frames && std::equal(aOut,aOut+frames,out),
              "held voice output changed when another voice started");
    }

    // Tracks are independent; each track glides only from its own held voice.
    {
        onezeroone::Shared s{};
        Player a(s,1,0,220), d(s,2,1,330);
        check(phaseTravel(a,p,0,out)==pitch(220)*frames,"track 0 first voice");
        check(phaseTravel(d,p,0,out)==pitch(330)*frames,"track 1 first voice");
        Player c(s,3,0,440), e(s,4,1,550), b(s,5,2,660);
        const u32 tc=phaseTravel(c,p,1,out);
        const u32 te=phaseTravel(e,p,1,out);
        const u32 tb=phaseTravel(b,p,1,out);
        check(tc>pitch(220)*frames && tc<pitch(230)*frames,"track 0 new voice must glide from track 0 held voice");
        check(te>pitch(330)*frames && te<pitch(340)*frames,"track 1 new voice must glide from track 1 held voice");
        check(tb==pitch(660)*frames,"voice on a track with no held voice must start at pitch");
        check(phaseTravel(a,p,1,out)==pitch(220)*frames && phaseTravel(d,p,1,out)==pitch(330)*frames,
              "held voices changed when another track started");
    }

    // Simultaneous starts never seed each other, in either render order.
    for (int order=0;order<2;++order) {
        onezeroone::Shared s{};
        Player a(s,1,0,220), b(s,2,0,440);
        u32 ta,tb;
        if (!order) { ta=phaseTravel(a,p,0,out); tb=phaseTravel(b,p,0,out); }
        else { tb=phaseTravel(b,p,0,out); ta=phaseTravel(a,p,0,out); }
        check(ta==pitch(220)*frames && tb==pitch(440)*frames,
              "same-block starts must not glide from each other");
    }
    // Two new voices while one is held both slide from the prior-block held voice.
    for (int order=0;order<2;++order) {
        onezeroone::Shared s{};
        Player a(s,1,0,220);
        check(phaseTravel(a,p,0,out)==pitch(220)*frames,"simultaneous anchor voice");
        Player b(s,2,0,440), c(s,3,0,660);
        u32 tb,tc;
        if (!order) { phaseTravel(a,p,1,out); tb=phaseTravel(b,p,1,out); tc=phaseTravel(c,p,1,out); }
        else { tc=phaseTravel(c,p,1,out); tb=phaseTravel(b,p,1,out); phaseTravel(a,p,1,out); }
        check(tb>pitch(220)*frames && tb<pitch(230)*frames
              && tc>pitch(220)*frames && tc<pitch(230)*frames,
              "simultaneous new voices must both glide from the held voice, not each other");
    }

    // A new Poly note is a known start: even a small change below the Legato
    // jump threshold must still begin at the held pitch.
    {
        Patch full=p; full.set(15,1.0);
        onezeroone::Shared s{};
        Player a(s,1,0,220);
        check(phaseTravel(a,full,0,out)==pitch(220)*frames,"full Porta anchor");
        Player b(s,2,0,225);
        const u32 tb=phaseTravel(b,full,1,out);
        // Within one cent of the anchor, allowing for fixed-point log interpolation.
        check(std::abs(1200.*std::log2(double(tb)/(pitch(220)*frames)))<1.,
              "Poly note near the held pitch must still start from the held pitch");
    }

    // Held-voice retuning keeps its voice-local Legato glide.
    {
        onezeroone::Shared s{};
        Player a(s,1,0,220), b(s,2,0,330);
        check(phaseTravel(a,p,0,out)==pitch(220)*frames && phaseTravel(b,p,0,out)==pitch(330)*frames,
              "legato anchors");
        a.setPitch(440);
        const u32 ta=phaseTravel(a,p,1,out);
        check(ta>pitch(220)*frames && ta<pitch(230)*frames,
              "held voice retune must not use another voice's pitch");
        check(phaseTravel(b,p,1,out)==pitch(330)*frames,"bystander changed during held retune");
    }

    // New voice uses the most recent other held voice's sounding pitch,
    // frozen from the prior block for render-order independence.
    {
        auto run=[&](bool cFirst,u32& cTravel,Signal& cSignal) {
            onezeroone::Shared s{};
            i32 buf[frames], cbuf[frames];
            Player a(s,1,0,220);
            check(phaseTravel(a,p,0,buf)==pitch(220)*frames,"mid-glide anchor");
            Player b(s,2,0,440);
            for (u32 f=1;f<=80;++f) {
                phaseTravel(a,p,f,buf);
                phaseTravel(b,p,f,buf);
            }
            Player c(s,3,0,660);
            if (cFirst) {
                cTravel=phaseTravel(c,p,81,cbuf);
                phaseTravel(b,p,81,buf);
                phaseTravel(a,p,81,buf);
            } else {
                phaseTravel(a,p,81,buf);
                phaseTravel(b,p,81,buf);
                cTravel=phaseTravel(c,p,81,cbuf);
            }
            cSignal.assign(cbuf,cbuf+frames);
        };
        u32 first=0, second=0;
        Signal firstSignal, secondSignal;
        run(false,first,firstSignal);
        run(true,second,secondSignal);
        check(first>pitch(240)*frames && first<pitch(350)*frames,
              "new voice must glide from the most recent held voice's sounding pitch, not an older voice or its target");
        check(first==second && std::equal(firstSignal.begin(),firstSignal.end(),secondSignal.begin()),
              "same-frame render order must not change a new voice's prior-block glide source");
    }

    // Release removes a voice from shared glide even while its tail is audible.
    {
        Patch env=p; env.set(14,.75); env.set(8,.05); env.set(9,.15); env.set(10,.85); env.set(11,.7);
        onezeroone::Shared s{};
        Player a(s,1,0,220);
        for (u32 f=0;f<12;++f) phaseTravel(a,env,f,out);
        a.release();
        Player b(s,2,0,440);
        const u32 ta=phaseTravel(a,env,12,aOut);
        const u32 tb=phaseTravel(b,p,12,bOut);
        check(!std::all_of(aOut,aOut+frames,silent),"release tail must remain audible");
        check(tb==pitch(440)*frames,"released voice must not seed a new glide");
        check(ta>0,"released voice stopped advancing its phase");
    }

    // Destroy removes held state; the same voice storage can start again and
    // glide from the remaining held voice.
    {
        onezeroone::Shared s{};
        Player a(s,1,0,220), b(s,2,0,330);
        check(phaseTravel(a,p,0,out)==pitch(220)*frames && phaseTravel(b,p,0,out)==pitch(330)*frames,
              "destroy anchors");
        check(phaseTravel(a,p,1,out)==pitch(220)*frames && phaseTravel(b,p,1,out)==pitch(330)*frames,
              "destroy held anchors");
        a.destroy();
        a.setPitch(550);
        a.start();
        const u32 ta=phaseTravel(a,p,2,aOut);
        check(ta>pitch(330)*frames && ta<pitch(340)*frames,
              "reused voice must glide from the remaining held voice");
        check(phaseTravel(b,p,2,bOut)==pitch(330)*frames,"remaining held voice changed");
        a.destroy();
        b.destroy();
        Player c(s,3,0,440);
        check(phaseTravel(c,p,3,out)==pitch(440)*frames,
              "destroy must remove held voices from shared glide");
    }

    // Porta zero bypasses shared glide.
    {
        Patch z=p; z.set(15,0);
        onezeroone::Shared s{};
        Player a(s,1,0,220);
        check(phaseTravel(a,p,0,out)==pitch(220)*frames,"zero-porta anchor");
        Player b(s,2,0,440);
        check(phaseTravel(b,z,1,out)==pitch(440)*frames,"Porta zero must bypass shared glide");
    }

    // Invalid contexts neither glide nor seed.
    {
        onezeroone::Shared s{};
        Player a(s,1,0,220);
        check(phaseTravel(a,p,0,out)==pitch(220)*frames,"invalid-context anchor");
        Player b(s,2,0,440), d(s,3,0,440);
        check(phaseTravel(b,p,1,out,8,true)==pitch(440)*frames,
              "unassigned track context must bypass shared glide");
        check(phaseTravel(d,p,1,out,~0u,false)==pitch(440)*frames,
              "context without a frame must bypass shared glide");
    }
    {
        onezeroone::Shared s{};
        Player a(s,1,0,220);
        check(phaseTravel(a,p,0,out,~0u,false)==pitch(220)*frames,"invalid prior context render");
        Player b(s,2,0,440);
        check(phaseTravel(b,p,1,out)==pitch(440)*frames,
              "voice rendered with an invalid context must not seed shared glide");
    }

    // The 16-bit frame ID wraps from 65535 to zero; track 7 is still valid.
    {
        onezeroone::Shared s{};
        Player a(s,1,7,220);
        check(phaseTravel(a,p,0xfffe,out)==pitch(220)*frames,"wrap anchor");
        check(phaseTravel(a,p,0xffff,out)==pitch(220)*frames,"wrap held");
        Player b(s,2,7,440);
        const u32 tb=phaseTravel(b,p,0,out);
        check(tb>pitch(220)*frames && tb<pitch(230)*frames,"frame ID must wrap at 16 bits on track 7");
    }

    std::printf("Shared Poly glide: staggered, tracks, simultaneous, near-target, sounding/order, release, destroy, zero Porta, invalid context, 16-bit wrap\n");
}
double meanSquare(const Signal& x,int start,int count) {
    double sum=0.;
    for (int i=start;i<start+count;++i) {
        const double s=x[i]/2147483648.;
        sum+=s*s;
    }
    return sum/count;
}
void mixer_motion() {
    // Two cycles per block keep deterministic sources block-periodic and
    // balanced across block halves while a held Gate note moves one layer.
    // Repeated cycles average the noise energy over many identical ramps.
    const double hz=rate*2./frames;
    constexpr int start=60,cycle=8,cycles=16,blocks=start+cycle*cycles+8;
    struct Source { unsigned slot; const char* name; double level; };
    const Source sources[]={{6,"Saw",.5},{5,"Pulse",.5},{7,"Sub",.5},{3,"Noise",.25}};
    Patch muted;
    muted.set(6,0);
    for (const auto& source : sources) {
        const bool noise=source.slot==3;
        Patch enabled=muted;
        enabled.set(source.slot,source.level);
        const Signal reference=render(enabled,hz,blocks);
        Signal moving(frames*blocks); Note note(hz);
        for (int b=0;b<blocks;++b) {
            const int rel=b-start;
            const bool active=rel>=0 && rel/cycle<cycles && rel%cycle<4;
            note.block(active?enabled:muted,moving.data()+b*frames);
        }
        const double steady=meanSquare(reference,20*frames,(blocks-20)*frames);
        double unmute=0.,mute=0.,upFirst=0.,upSecond=0.,downFirst=0.,downSecond=0.;
        double held=0.,residual=0.;
        for (int c=0;c<cycles;++c) {
            const int s=(start+c*cycle)*frames;
            const double uf=meanSquare(moving,s,frames/2);
            const double us=meanSquare(moving,s+frames/2,frames/2);
            const double df=meanSquare(moving,s+4*frames,frames/2);
            const double ds=meanSquare(moving,s+4*frames+frames/2,frames/2);
            upFirst+=uf; upSecond+=us; downFirst+=df; downSecond+=ds;
            unmute+=(uf+us)*.5; mute+=(df+ds)*.5;
            held+=.5*(meanSquare(moving,s+2*frames,frames)
                      +meanSquare(moving,s+3*frames,frames));
            residual+=.5*(meanSquare(moving,s+6*frames,frames)
                          +meanSquare(moving,s+7*frames,frames));
        }
        const double gain=10.*std::log10(held/cycles/steady);
        check(steady>1e-7 && std::abs(gain)<(noise?1.:.2),
              "held source level did not reach its static gain");
        check(residual/cycles<steady*1e-6
              && meanSquare(moving,0,start*frames)<steady*1e-6
              && meanSquare(moving,(start+cycles*cycle)*frames,8*frames)<steady*1e-6,
              "muted source did not reach silence");
        const double ratios[2]={unmute/cycles/steady,mute/cycles/steady};
        check(upSecond>2.*upFirst && downFirst>2.*downSecond,
              "mixer energy must rise on unmute and fall on mute");
        // A linear amplitude ramp has one third the steady-state power.
        const double lo=noise?.18:.22, hi=noise?.52:.46;
        check(ratios[0]>lo && ratios[0]<hi && ratios[1]>lo && ratios[1]<hi,
              "mixer transition did not spend one block on a linear ramp");
        std::printf("%s mixer block ratios %.2f / %.2f (held %+.1f dB)\n",
                    source.name,ratios[0],ratios[1],gain);
    }
}
void modulation_motion(int control,const char* name) {
    // Place the closed end near the filter knee, not in the fixed-point
    // noise floor. Gate keeps the VCA out of the comparison.
    const double hz=1760.;
    Patch from;
    from.set(0,.84);from.set(9,0);from.set(10,.25);
    Patch to=from;
    to.set(control,1);
    constexpr int phaseBlocks=120,blocks=3*phaseBlocks;
    const Signal a=render(from,hz,blocks),b=render(to,hz,blocks);
    Signal moving(blocks*frames); Note note(hz);
    for (int i=0;i<blocks;++i) note.block(i/phaseBlocks==1?to:from,moving.data()+i*frames);
    const int window=static_cast<int>(rate*.01);
    auto level=[&](const Signal& x,int start,int ms) {
        return line(x,hz,start+static_cast<int>(rate*ms/1000),window);
    };
    const double low=level(a,phaseBlocks*frames,20), high=level(b,phaseBlocks*frames,20);
    const double span=db(high,low);
    check(low>.001 && span>20,"modulation test needs two resolved tones with clear contrast");
    for (int n=1;n<=2;++n) {
        const int start=n*phaseBlocks*frames;
        const Signal& fromSignal=n==1?a:b;
        const Signal& toSignal=n==1?b:a;
        const double jump=db(level(toSignal,start,20),level(fromSignal,start,20));
        const double progress=db(level(moving,start,2),level(fromSignal,start,2))/jump;
        check(progress>.05 && progress<.9,
              "held modulation jump did not start smoothly");
        check(std::abs(db(level(moving,start,130),level(toSignal,start,130)))<.2,
              "held modulation jump did not settle to its target");
    }
    std::printf("%s knob jump: %.1f dB static span\n",name,span);
}
}
int main() {
    sources();widthEdges();width();envelope_and_tracking();filtered_saw_peak();resonance();cutoff_motion();
    mixer_motion();modulation_motion(2,"Env Amount");modulation_motion(13,"Key Track");
    vca();glide();lifecycle();shared_glide();
}
