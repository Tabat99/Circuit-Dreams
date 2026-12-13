/* SPDX-License-Identifier: GPL-3.0-or-later
 * Original Circuit Dreams project by mjd.
 * See NOTICE in the project root for GPLv3 section 7 terms.
 */
/* Collapse touched, two-wire junctions without changing the rendered route.
   Included after wire_points(), pin() and the document editing helpers. */
static bool wf_append(EdPoint *path, unsigned *count, unsigned capacity, EdPoint p) {
  if (*count && fabsf(path[*count-1].x-p.x)<.01f &&
                fabsf(path[*count-1].y-p.y)<.01f) return true;
  while (*count>=2) {
    EdPoint a=path[*count-2],b=path[*count-1];
    bool straight=(fabsf(a.x-b.x)<.01f && fabsf(b.x-p.x)<.01f &&
                   (b.y-a.y)*(p.y-b.y)>=0) ||
                  (fabsf(a.y-b.y)<.01f && fabsf(b.y-p.y)<.01f &&
                   (b.x-a.x)*(p.x-b.x)>=0);
    if (!straight) break;
    --*count;
  }
  if (*count==capacity) return false;
  path[(*count)++]=p;
  return true;
}
/* Merge the wire ends. */
static unsigned merge_wire_ends(App *a, unsigned first, unsigned second) {
  bool touched[CD_MAX_NODES]={0};
  if (first<a->doc.nodes) touched[first]=true;
  if (second<a->doc.nodes) touched[second]=true;
  unsigned merged=0;
  for (;;) {
    bool changed=false;
    for (unsigned node=0;node<a->doc.nodes;node++) {
      if (!touched[node] || a->doc.node[node].type!=CD_JUNCTION || a->doc.node[node].bus_anchor) continue;
      unsigned indices[2]={0},degree=0;
      for (unsigned w=0;w<a->doc.wires;w++) {
        const EdWire *wire=&a->doc.wire[w];
        unsigned ends=(wire->source==node)+(wire->target==node);
        if (ends && degree<2) indices[degree]=w;
        degree+=ends;
      }
      if (degree!=2 || indices[0]==indices[1]) continue;
      EdWire old[2]={a->doc.wire[indices[0]],a->doc.wire[indices[1]]};
      unsigned outer[2],terminal[2];bool output[2];
      for (unsigned k=0;k<2;k++) {
        bool from_join=old[k].source==node;
        outer[k]=from_join?old[k].target:old[k].source;
        terminal[k]=from_join?old[k].input:old[k].output;
        output[k]=from_join?(old[k].flags&2)!=0:!(old[k].flags&1);
      }
      /* Keep loops and terminals, even if they happen to occupy this point. */
      if (outer[0]==node || outer[1]==node ||
          (outer[0]==outer[1] && terminal[0]==terminal[1] && output[0]==output[1])) continue;
      float jx,jy;pin(a,node,false,0,&jx,&jy);
      bool anchored=false;
      for (unsigned n=0;n<a->doc.nodes && !anchored;n++) {
        if (a->doc.node[n].type==CD_JUNCTION) continue;
        for (unsigned side=0;side<2 && !anchored;side++) {
          unsigned pins=side?ed_visible_outputs(&a->doc.node[n]):ed_visible_inputs(&a->doc.node[n]);
          for (unsigned p=0;p<pins;p++) {
            float x,y;pin(a,n,side!=0,p,&x,&y);
            if (fabsf(x-jx)<.01f && fabsf(y-jy)<.01f) {anchored=true;break;}
          }
        }
      }
      if (anchored) continue;
      EdPoint path[2*ED_WIRE_VERTICES];unsigned count=0;
      bool ok=true;
      for (unsigned k=0;k<2 && ok;k++) {
        float ax,ay,bx,by,px[ED_WIRE_VERTICES],py[ED_WIRE_VERTICES];
        pin(a,old[k].source,!(old[k].flags&1),old[k].output,&ax,&ay);
        pin(a,old[k].target,(old[k].flags&2)!=0,old[k].input,&bx,&by);
        unsigned vertices=wire_points(a,ax,ay,bx,by,&a->doc.wire[indices[k]],px,py);
        if (vertices<2 || vertices>ED_WIRE_VERTICES) {ok=false;break;}
        bool reverse=k==0?old[k].source==node:old[k].target==node;
        for (unsigned i=0;i<vertices && ok;i++) {
          unsigned p=reverse?vertices-1-i:i;
          ok=wf_append(path,&count,2*ED_WIRE_VERTICES,(EdPoint){wx(a,px[p]),wy(a,py[p])});
        }
      }
      if (!ok || count<2 || count-2>ED_WIRE_POINTS) continue;
      EdWire wire={0};
      wire.source=outer[0];wire.output=terminal[0];
      wire.target=outer[1];wire.input=terminal[1];
      wire.flags=(output[0]?0:1)|(output[1]?2:0);
      wire.points=count-2;
      for (unsigned p=0;p<wire.points;p++) wire.point[p]=path[p+1];
      a->doc.wire[indices[0]]=wire;
      memmove(&a->doc.wire[indices[1]],&a->doc.wire[indices[1]+1],
              (a->doc.wires-indices[1]-1)*sizeof a->doc.wire[0]);
      memset(&a->doc.wire[--a->doc.wires],0,sizeof a->doc.wire[0]);
      touched[outer[0]]=touched[outer[1]]=true;
      /* No remaining wire refers to this node. ed_delete remaps other IDs. */
      ed_delete(&a->doc,node);
      memmove(&touched[node],&touched[node+1],(CD_MAX_NODES-node-1)*sizeof touched[0]);
      touched[CD_MAX_NODES-1]=false;
      memmove(&a->selection[node],&a->selection[node+1],
              (CD_MAX_NODES-node-1)*sizeof a->selection[0]);
      a->selection[CD_MAX_NODES-1]=false;
      if (a->selected==(int)node) a->selected=-1;else if(a->selected>(int)node)--a->selected;
      if (a->source==(int)node) a->source=-1;else if(a->source>(int)node)--a->source;
      if (a->drag==(int)node) a->drag=-1;else if(a->drag>(int)node)--a->drag;
      a->selected_wire=a->drag_wire=-1;
      memset(a->wire_selection,0,sizeof a->wire_selection);
      merged++;changed=true;break;
    }
    if (!changed) return merged;
  }
}
