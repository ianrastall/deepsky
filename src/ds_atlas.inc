/* Planet and zone views are schematics of the S/P/Z/C/D hierarchy. The country
 * view uses stored site coordinates and the same roads used by travel. */
static uint32_t atlas_region_start(const DsPlanetView *planet, uint32_t region) {
    uint32_t lo = 0, hi = planet->site_count;
    while (lo < hi) {
        uint32_t mid = lo+(hi-lo)/2;
        if (planet->sites[mid].region_id < region) lo=mid+1;
        else hi=mid;
    }
    return lo;
}

static uint32_t atlas_site(const DsHudApp *app) {
    return app->atlas_selected ? app->atlas_site : app->world.cur_site->site_id;
}

static uint32_t atlas_region(const DsHudApp *app) {
    return app->atlas_selected ? app->atlas_region : app->world.cur_site->region_id;
}

static uint32_t atlas_country(const DsHudApp *app) {
    return app->atlas_selected ? app->atlas_zone : app->world.cur_zone ? app->world.cur_zone->zone_id : 0;
}

static void atlas_open_site(DsHudApp *app, uint32_t site, unsigned scale) {
    const DsPlanetView *p = &app->world.planet;
    if (site >= p->site_count) return;
    uint32_t region = p->sites[site].region_id;
    if (region >= p->region_count || p->regions[region].zone_id >= p->zone_count) return;
    app->atlas_selected=true;
    app->atlas_site=site;
    app->atlas_region=region;
    app->atlas_zone=p->regions[region].zone_id;
    app->zoom_tier=(uint8_t)scale;
}

static void atlas_open_region(DsHudApp *app, uint32_t region, unsigned scale, bool prefer_party) {
    const DsPlanetView *p = &app->world.planet;
    if (region >= p->region_count) return;
    uint32_t site = prefer_party && app->world.cur_site->region_id == region ?
                    app->world.cur_site->site_id : atlas_region_start(p,region);
    if (site < p->site_count && p->sites[site].region_id == region) atlas_open_site(app,site,scale);
}

static void atlas_open_country(DsHudApp *app, uint32_t country) {
    const DsPlanetView *p = &app->world.planet;
    if (country >= p->zone_count || !p->zones[country].region_count) return;
    uint32_t region = app->world.cur_region && app->world.cur_region->zone_id == country ?
                      app->world.cur_region->region_id :
                      p->zones[country].first_region;
    atlas_open_region(app,region,3,true);
}

static void atlas_hit(DsHudApp *app, RECT box, uint8_t kind, uint32_t id) {
    if (id > 0xffffffu) return;
    add_hit(app,box.left,box.top,box.right,box.bottom,kind,(uint8_t)(id>>16),(uint16_t)id);
}

static void atlas_box(DsHudApp *app, const DsGfx *g, RECT box, const char *name, bool here,
                      uint8_t hit, uint32_t id) {
    COLORREF edge = here ? g->th->accent : g->th->border;
    int pad = sc(g,6);
    draw_rect(g->dc,box.left,box.top,box.right,box.bottom,here ? g->th->tab_act : g->th->bg);
    draw_frame(g->dc,box.left,box.top,box.right,box.bottom,edge,here ? 2 : 1);
    draw_text_u8(g->dc,g->f_table,here ? g->th->accent : g->th->ink,box.left+pad,box.top,box.right-pad,box.bottom,
                 DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,name);
    atlas_hit(app,box,hit,id);
}

static int atlas_caption(const DsGfx *g, int left, int top, int right, const char *title, const char *note) {
    int pad=sc(g,12), line=sc(g,29);
    draw_text_u8(g->dc,g->f_h2,g->th->ink,left+pad,top+sc(g,3),right-pad,top+line,
                 DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,title);
    draw_text_u8(g->dc,g->f_caps,g->th->muted,left+pad,top+line,right-pad,top+line+sc(g,20),
                 DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,note);
    return top+line+sc(g,24);
}

static void draw_planet_atlas(DsHudApp *app,const DsGfx *g,int left,int top,int right,int bottom) {
    const DsWorld *w=&app->world;
    const DsPlanetView *p=&w->planet;
    if (!p->domain_count) return;
    top=atlas_caption(g,left,top,right,w->lex_seg[1],"Planet schematic  ·  Choose a zone to open its countries");
    int pad=sc(g,12), gap=sc(g,9), columns=right-left>=sc(g,670) && p->domain_count>1 ? 2 : 1;
    int rows=((int)p->domain_count+columns-1)/columns;
    int width=(right-left-2*pad+gap)/columns, height=(bottom-top-pad+gap)/rows;
    for (uint32_t d=0;d<p->domain_count && height>sc(g,44);++d) {
        const DsDomainRec *dm=&p->domains[d];
        int x=left+pad+(int)d%columns*width, y=top+(int)d/columns*height;
        int edge=x+width-gap;
        draw_rect(g->dc,x,y,edge,y+height-gap,g->th->ribbon);
        draw_frame(g->dc,x,y,edge,y+height-gap,g->th->border,1);
        unsigned count = (dm->zone_count && dm->first_zone < p->zone_count)
                       ? (dm->zone_count < p->zone_count - dm->first_zone ? dm->zone_count : p->zone_count - dm->first_zone)
                       : 0u;
        char title[112];
        if (count > 0u) {
            snprintf(title,sizeof(title),"Z%u–Z%u  ·  %s",
                     dm->first_zone + 1u, dm->first_zone + count, g_mode_lbl[dm->traversal_mode%5u]);
        } else {
            snprintf(title,sizeof(title),"%s",g_mode_lbl[dm->traversal_mode%5u]);
        }
        draw_text_u8(g->dc,g->f_table_head,g->th->ink,x+pad,y,edge-pad,y+sc(g,27),
                     DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,title);
        if (!count) continue;
        int cols=count<=4 ? (int)count : ((int)count+1)/2;
        int row_count=((int)count+cols-1)/cols;
        int inner=width-gap-pad*2, row=(height-gap-sc(g,32))/row_count;
        for (unsigned j=0;j<count && row>=sc(g,15);++j) {
            uint32_t id=dm->first_zone+j;
            int cell_x=x+pad+((int)j%cols)*inner/cols, cell_y=y+sc(g,27)+((int)j/cols)*row;
            RECT box={cell_x,cell_y,x+pad+((int)j%cols+1)*inner/cols-sc(g,4),cell_y+row-sc(g,4)};
            char zcode[24];
            snprintf(zcode,sizeof(zcode),"Z%u",id+1u);
            atlas_box(app,g,box,zcode,
                      w->cur_zone && w->cur_zone->zone_id==id,DS_HIT_ATLAS_COUNTRY,id);
        }
    }
}

static void draw_country_atlas(DsHudApp *app,const DsGfx *g,int left,int top,int right,int bottom) {
    const DsWorld *w=&app->world;
    const DsPlanetView *p=&w->planet;
    uint32_t id=atlas_country(app);
    if (id>=p->zone_count) return;
    const DsZoneRec *zone=&p->zones[id];
    char ztitle[24], note[128];
    snprintf(ztitle,sizeof(ztitle),"Z%u",id+1u);
    const DsSocietyRec *soc=zone->society_id<p->society_count ? &p->societies[zone->society_id] : NULL;
    snprintf(note,sizeof(note),"%s  ·  Choose a country to see its roads and sites",
             soc ? ds_bin_str(&p->bin,soc->name,NULL) : "Zone schematic");
    top=atlas_caption(g,left,top,right,ztitle,note);
    if (!zone->region_count || zone->first_region>=p->region_count) return;
    uint32_t count=zone->region_count < p->region_count-zone->first_region ?
                   zone->region_count : p->region_count-zone->first_region;
    int pad=sc(g,12), gap=sc(g,8), cols=(right-left>=sc(g,530) && count>2) ? 3 : 2;
    int rows=((int)count+cols-1)/cols, width=(right-left-2*pad+gap)/cols;
    int height=plan_min(sc(g,94),(bottom-top-pad+gap)/rows);
    for (uint32_t j=0;j<count && height>=sc(g,25);++j) {
        uint32_t region=zone->first_region+j;
        int x=left+pad+(int)j%cols*width, y=top+(int)j/cols*height;
        RECT box={x,y,x+width-gap,y+height-gap};
        char ccode[24];
        snprintf(ccode,sizeof(ccode),"Z%uC%u",id+1u,j+1u);
        atlas_box(app,g,box,ccode,
                  w->cur_site->region_id==region,DS_HIT_ATLAS_REGION,region);
    }
}

static POINT atlas_position(const DsSiteRec *s,int x,int y,int dx,int dy,int min_x,int min_y) {
    return (POINT){x+(s->map_x-min_x)*dx,y+(s->map_y-min_y)*dy};
}

static void draw_region_atlas(DsHudApp *app,const DsGfx *g,int left,int top,int right,int bottom) {
    const DsWorld *w=&app->world;
    const DsPlanetView *p=&w->planet;
    uint32_t region=atlas_region(app);
    if (region>=p->region_count) return;
    uint32_t first=atlas_region_start(p,region), end=atlas_region_start(p,region+1);
    if (first>=end) return;
    uint32_t zid = p->regions[region].zone_id;
    uint32_t c_num = (zid < p->zone_count && region >= p->zones[zid].first_region)
                   ? (region - p->zones[zid].first_region + 1u) : (region + 1u);
    char ctitle[32], note[128];
    snprintf(ctitle,sizeof(ctitle),"Z%uC%u",zid+1u,c_num);
    snprintf(note,sizeof(note),"%u sites  ·  Large marks indicate built dungeons  ·  Choose a site to inspect it",end-first);
    top=atlas_caption(g,left,top,right,ctitle,note);
    chart_grid(g,left+sc(g,10),top,right-sc(g,10),bottom-sc(g,10));
    const DsSiteRec *initial=&p->sites[first];
    int min_x=initial->map_x,max_x=min_x,min_y=initial->map_y,max_y=min_y;
    for (uint32_t i=first+1;i<end;++i) {
        min_x=plan_min(min_x,p->sites[i].map_x);
        max_x=plan_max(max_x,p->sites[i].map_x);
        min_y=plan_min(min_y,p->sites[i].map_y);
        max_y=plan_max(max_y,p->sites[i].map_y);
    }
    int pad=sc(g,13);
    int dx=plan_min(sc(g,60),(right-left-4*pad)/plan_max(1,max_x-min_x));
    int dy=plan_min(sc(g,69),(bottom-top-4*pad)/plan_max(1,max_y-min_y));
    if (dx<sc(g,5) || dy<sc(g,5)) return;
    int x=left+(right-left-(max_x-min_x)*dx)/2, y=top+(bottom-top-(max_y-min_y)*dy)/2;
    int r=plan_min(sc(g,5),plan_min(dx/3,dy/3)), hit=plan_min(sc(g,13),plan_min(dx/2,dy/2));
    for (uint32_t i=first;i<end;++i) {
        POINT a=atlas_position(&p->sites[i],x,y,dx,dy,min_x,min_y);
        const DsSiteIndex *range=&p->index[i];
        for (uint32_t j=range->links;j<range->mechs;++j) {
            const DsLinkRec *e=&p->links[p->refs[j]];
            if (e->from_site!=i || e->to_body_id!=DS_NONE_U16 || e->to_site==i ||
                e->to_site<first || e->to_site>=end) continue;
            POINT b=atlas_position(&p->sites[e->to_site],x,y,dx,dy,min_x,min_y);
            unsigned state=ds_world_link_state(w,e);
            COLORREF color=state==1 || state==2 ? g->th->muted : g->th->border;
            draw_line(g->dc,a.x,a.y,b.x,b.y,color,1);
            if (e->back_way==0xff && dx>sc(g,20)) passage_chevron(g,a,b,color);
        }
    }
    for (uint32_t i=first;i<end;++i) {
        POINT a=atlas_position(&p->sites[i],x,y,dx,dy,min_x,min_y);
        bool here=i==w->cur_site->site_id;
        bool hovered=app->hover_kind==DS_HIT_ATLAS_SITE && app->hover_param==i;
        COLORREF ink=here || hovered ? g->th->accent : g->th->ink;
        if (p->sites[i].level_count) draw_rect(g->dc,a.x-r,a.y-r,a.x+r+1,a.y+r+1,ink);
        else draw_rect(g->dc,a.x-r/2,a.y-r/2,a.x+r/2+1,a.y+r/2+1,ink);
        if (here || hovered) draw_frame(g->dc,a.x-r-3,a.y-r-3,a.x+r+4,a.y+r+4,ink,1);
        RECT box={a.x-hit,a.y-hit,a.x+hit,a.y+hit};
        atlas_hit(app,box,DS_HIT_ATLAS_SITE,i);
    }
    for (uint32_t i=first;i<end;++i) {
        bool here=i==w->cur_site->site_id, hovered=app->hover_kind==DS_HIT_ATLAS_SITE && app->hover_param==i;
        if (!here && !hovered && (!p->sites[i].level_count || dy<sc(g,58) || dx<sc(g,25))) continue;
        POINT a=atlas_position(&p->sites[i],x,y,dx,dy,min_x,min_y);
        int head=sc(g,21), reach=sc(g,16), half=sc(g,72);
        int base=a.y - reach, stem_from=a.y-r-3, stem_to=base;
        if (here) { base=a.y+reach+head; stem_from=a.y+r+3; stem_to=base-head; }
        COLORREF ink=here || hovered ? g->th->accent : g->th->muted;
        int l=plan_max(left+pad,a.x-half), right_edge=plan_min(right-pad,a.x+half);
        if (base-head<top || base>=bottom) continue;
        char name[32];
        snprintf(name,sizeof(name),"D%u",i-first+1u);
        draw_line(g->dc,a.x,stem_from,a.x,stem_to,g->th->border,1);
        draw_rect(g->dc,l,base-head,right_edge,base,g->th->bg_alt);
        draw_text_u8(g->dc,g->f_caps,ink,l,base-head,right_edge,base,
                     DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS,name);
    }
}
