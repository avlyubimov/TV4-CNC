/* Folder search is created lazily on the LVGL task. The keypad edits an
 * independent draft. Discarding the draft never requests storage access. */
static const char *const latin_map[]={
    "1","2","3","4","5","6","7","8","9","0","-","_","\n",
    "Q","W","E","R","T","Y","U","I","O","P","\n",
    "A","S","D","F","G","H","J","K","L","\n",
    "Z","X","C","V","B","N","M",".",""
};
static const char *const russian_map[]={
    "1","2","3","4","5","6","7","8","9","0","-","_","\n",
    "Й","Ц","У","К","Е","Н","Г","Ш","Щ","З","Х","Ъ","\n",
    "Ф","Ы","В","А","П","Р","О","Л","Д","Ж","Э","\n",
    "Я","Ч","С","М","И","Т","Ь","Б","Ю","Ё",".",""
};
static lv_obj_t *search_panel,*search_field,*search_keys,*search_apply,*search_hint;
static bool search_ru;
static char search_draft[PROGRAM_FILTER_SIZE];
enum { FILE_LANG, FILE_SPACE, FILE_ERASE, FILE_CLEAR, FILE_CANCEL, FILE_APPLY };

static unsigned query_length(void) {
    unsigned count=0;
    for(const unsigned char *p=(const unsigned char *)search_draft;*p;p++)
        if((*p&0xc0u)!=0x80u)count++;
    return count;
}
static void refresh_query(void) {
    unsigned length=query_length();
    lv_label_set_text_fmt(search_hint,tr(NULL,S_FILE_SEARCH_HINT),length,(unsigned)PROGRAM_FILTER_CHARS);
    lv_obj_set_style_text_color(search_hint,lv_color_hex(length==PROGRAM_FILTER_CHARS?0xffcc69:0xabc7dc),0);
    lv_label_set_text(search_field,search_draft[0]?search_draft:tr(NULL,S_FILE_SEARCH_PLACEHOLDER));
    lv_obj_set_style_text_color(search_field,lv_color_hex(search_draft[0]?0x73e1ff:0x8aabba),0);
    lv_obj_set_state(search_apply,LV_STATE_DISABLED,!search_draft[0]);
}
static void query_append(const char *letter) {
    size_t bytes=strlen(search_draft);
    if(!letter || bytes+strlen(letter)>=sizeof(search_draft))return;
    if(query_length()>=PROGRAM_FILTER_CHARS)return;
    strcpy(search_draft+bytes,letter);
    refresh_query();
}
static void query_input(lv_event_t *event) {
    lv_obj_t *keys=lv_event_get_target(event);
    uint32_t key=lv_buttonmatrix_get_selected_button(keys);
    if(key!=LV_BUTTONMATRIX_BUTTON_NONE)query_append(lv_buttonmatrix_get_button_text(keys,key));
}
static void query_layout(void) {
    lv_buttonmatrix_set_map(search_keys,search_ru?russian_map:latin_map);
    lv_buttonmatrix_set_button_ctrl_all(search_keys,LV_BUTTONMATRIX_CTRL_NO_REPEAT);
}
static void query_control(lv_event_t *event) {
    unsigned action=(unsigned)(uintptr_t)lv_event_get_user_data(event);
    switch(action) {
    case FILE_LANG:
        search_ru=!search_ru;
        query_layout();
        lv_label_set_text_static(lv_obj_get_child(lv_event_get_target(event),0),
                                 tr(NULL,search_ru?S_SEARCH_EN:S_SEARCH_RU));
        break;
    case FILE_SPACE:
        if(search_draft[0] && search_draft[strlen(search_draft)-1]!=' ')query_append(" ");
        break;
    case FILE_ERASE: {
        size_t n=strlen(search_draft);
        if(n) {
            do { --n; } while(n && ((unsigned char)search_draft[n]&0xc0u)==0x80u);
            search_draft[n]='\0';
        }
        refresh_query();break;
    }
    case FILE_CLEAR:
        search_draft[0]='\0';refresh_query();break;
    case FILE_CANCEL: program_intent=PROGRAM_SEARCH;break;
    case FILE_APPLY:
        if(search_draft[0])program_intent=PROGRAM_MATCH;
        break;
    }
}
static void close_search(void) {
    if(!search_panel)return;
    lv_obj_delete(search_panel);
    search_panel=NULL;
    if(view==VIEW_PROGRAM)lv_obj_remove_flag(program_panel,LV_OBJ_FLAG_HIDDEN);
}
static void open_search(void) {
    memcpy(search_draft,program_filter,sizeof(search_draft));
    lv_obj_add_flag(program_panel,LV_OBJ_FLAG_HIDDEN);
    search_panel=panel(lv_obj_get_parent(program_panel),89,56,705,347,0x14212b);
    lv_obj_add_flag(search_panel,LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *title=label(search_panel,tr(NULL,S_FILE_SEARCH_TITLE),14,8,283);
    lv_obj_set_style_text_font(title,&tv4_ru_20,0);
    search_hint=label(search_panel,"",14,37,298);
    lv_obj_t *field=panel(search_panel,322,7,368,52,0x06131c);
    search_field=label(field,"",12,11,343);
    lv_obj_set_style_text_font(search_field,&tv4_ru_20,0);
    lv_label_set_long_mode(search_field,LV_LABEL_LONG_DOT);
    search_keys=lv_buttonmatrix_create(search_panel);
    lv_obj_set_pos(search_keys,14,70);
    lv_obj_set_size(search_keys,676,206);
    lv_obj_set_style_bg_color(search_keys,lv_color_hex(0x14212b),0);
    lv_obj_set_style_border_width(search_keys,0,0);
    lv_obj_set_style_pad_all(search_keys,0,0);
    lv_obj_set_style_pad_gap(search_keys,6,0);
    lv_obj_set_style_text_font(search_keys,&tv4_ru_20,LV_PART_ITEMS);
    lv_obj_set_style_text_color(search_keys,lv_color_hex(0xffffff),LV_PART_ITEMS);
    lv_obj_set_style_bg_color(search_keys,lv_color_hex(0x243d50),LV_PART_ITEMS);
    lv_obj_set_style_bg_color(search_keys,lv_color_hex(0x008dcc),LV_PART_ITEMS|LV_STATE_PRESSED);
    lv_obj_set_style_border_color(search_keys,lv_color_hex(0x557188),LV_PART_ITEMS);
    lv_obj_set_style_border_width(search_keys,1,LV_PART_ITEMS);
    lv_obj_set_style_radius(search_keys,6,LV_PART_ITEMS);
    query_layout();
    lv_obj_add_event_cb(search_keys,query_input,LV_EVENT_VALUE_CHANGED,NULL);
    const string_id labels[]={search_ru?S_SEARCH_EN:S_SEARCH_RU,S_FILE_SPACE,S_BACKSPACE,S_CLEAR,S_CANCEL,S_FILE_SEARCH_APPLY};
    static const int x[]={14,108,227,341,460,574};
    static const int widths[]={85,110,105,110,105,116};
    for(unsigned i=0;i<=FILE_APPLY;i++) {
        lv_obj_t *key=button(search_panel,labels[i],-1,x[i],286,widths[i],51,i==FILE_APPLY);
        lv_obj_add_flag(key,LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(key,query_control,LV_EVENT_CLICKED,(void *)(uintptr_t)i);
        if(i==FILE_APPLY)search_apply=key;
    }
    lv_obj_set_style_opa(search_apply,LV_OPA_50,LV_STATE_DISABLED);
    refresh_query();
}
