#include "PoseShaders.h"

namespace orion::graphics {
const char* const skinKernel = R"GLSL(#version 430 core
layout(local_size_x=64) in;
struct Material { vec4 point; vec4 joint; vec4 weights; vec4 field[4]; };
layout(std430,binding=0) readonly buffer Surface { Material samples[]; };
layout(std430,binding=1) readonly buffer Joints { vec4 palette[]; };
layout(std430,binding=2) writeonly buffer Result { float outputData[]; };
uniform mat3 motion[4];
uniform uint count;
vec4 product(vec4 a, vec4 b) {
    return vec4(a.w*b.xyz+b.w*a.xyz+cross(a.xyz,b.xyz),a.w*b.w-dot(a.xyz,b.xyz));
}
void main(){
    uint i=gl_GlobalInvocationID.x;
    if(i>=count) return;
    Material samplePoint=samples[i];
    vec4 reference=palette[2*int(samplePoint.point.w)];
    vec4 real=vec4(0), dual=vec4(0);
    vec3 lift=vec3(0);
    for(int j=0;j<4;j++){
        int base=2*int(samplePoint.joint[j]);
        vec4 part=palette[base];
        float w=samplePoint.weights[j]*(dot(part,reference)<0 ? -1 : 1);
        real+=w*part;
        dual+=w*palette[base+1];
        lift+=motion[j]*samplePoint.field[j].xyz;
    }
    float inv=inversesqrt(dot(real,real));
    real*=inv;
    vec3 p=samplePoint.point.xyz;
    p+=2*cross(real.xyz,cross(real.xyz,p)+real.w*p);
    p+=2*inv*product(dual,vec4(-real.xyz,real.w)).xyz+lift;
    for(uint k=0;k<3;k++) outputData[3*i+k]=p[k];
}
)GLSL";

const char* const normalKernel = R"GLSL(#version 430 core
layout(local_size_x=64) in;
layout(std430,binding=3) readonly buffer Rest { uint attributes[]; };
layout(std430,binding=4) writeonly buffer Stream { uint expanded[]; };
uniform bool emitVertices;
layout(std430,binding=0) readonly buffer Neighbours { uint fan[]; };
layout(std430,binding=1) readonly buffer Points { float xyz[]; };
layout(std430,binding=2) writeonly buffer Result { float outputData[]; };
uniform uint count;
vec3 atPoint(uint i) { return vec3(xyz[3*i],xyz[3*i+1],xyz[3*i+2]); }
void main(){
    uint i=gl_GlobalInvocationID.x;
    if(i>=count) return;
    vec3 p=atPoint(i), n=vec3(0);
    for(uint j=fan[i];j<fan[i+1];j+=3)
        n+=cross(atPoint(fan[j])-p,atPoint(fan[j+1])-p);
    n=length(n)>1e-12 ? normalize(n) : vec3(0);
    for(uint k=0;k<3;k++) outputData[3*i+k]=n[k];
    if(!emitVertices) return;
    for(uint j=fan[i];j<fan[i+1];j+=3) {
        uint base=16*fan[j+2];
        for(uint k=0;k<3;k++){
            expanded[base+k]=floatBitsToUint(p[k]);
            expanded[base+3+k]=n==vec3(0) ? attributes[base+3+k] : floatBitsToUint(n[k]);
        }
        for(uint k=6;k<16;k++) expanded[base+k]=attributes[base+k];
    }
}
)GLSL";

const char* const distanceKernel = R"GLSL(#version 430 core
layout(local_size_x=64) in;
layout(std430,binding=0) readonly buffer Tree { vec4 nodes[]; };
layout(std430,binding=1) readonly buffer Points { float xyz[]; };
layout(std430,binding=2) writeonly buffer Result { vec4 contacts[]; };
layout(std430,binding=3) readonly buffer Faces { vec4 faces[]; };
uniform uint count;
float squared(vec3 v) { return dot(v,v); }
float bound(uint node, vec3 p) {
    return squared(p-clamp(p,nodes[3*node].xyz,nodes[3*node+1].xyz));
}
vec3 closest(uint first,vec3 p,vec3 normal){
    vec3 hit=vec3(0);
    float best=3.402823e38;
    bool inside=true;
    for(uint j=0;j<3;j++){
        vec3 a=faces[first+j].xyz;
        vec3 edge=faces[first+(j+1)%3].xyz-a;
        vec3 d=p-a;
        inside=inside && dot(cross(edge,d),normal)>=0;
        vec3 q=a+edge*clamp(dot(d,edge)/squared(edge),0,1);
        float dist=squared(p-q);
        if(dist<best) {best=dist;hit=q;}
    }
    return inside ? p-normal*dot(p-faces[first].xyz,normal) : hit;
}
void main(){
    uint i=gl_GlobalInvocationID.x;
    if(i>=count) return;
    vec3 p=vec3(xyz[3*i],xyz[3*i+1],xyz[3*i+2]);
    vec3 hit=vec3(0), normal=vec3(0);
    float best=3.402823e38;
    uint stack[24];
    int top=1;
    stack[0]=0;
    while(top>0){
        uint node=stack[--top];
        if(bound(node,p)>best) continue;
        uvec3 range=uvec3(nodes[3*node+2].xyz);
        if(range.z!=0){
            uint a=range.z,b=a+1;
            bool left=bound(a,p)<bound(b,p);
            stack[top++]=left?b:a;
            stack[top++]=left?a:b;
        }else{
            for(uint j=range.x;j<range.y;j++){
                vec3 n=faces[j*4+3].xyz;
                vec3 q=closest(j*4,p,n);
                float d=squared(q-p);
                if(d<best || (d==best && abs(dot(p-q,n))>abs(dot(p-q,normal)))){
                    hit=q; best=d; normal=n;
                }
            }
        }
    }
    contacts[i]=vec4(hit,sqrt(best)*(dot(p-hit,normal)<0 ? -1 : 1));
}
)GLSL";
}
