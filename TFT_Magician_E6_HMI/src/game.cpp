int pieces[2] = {5, 5};
type player = type::EMPTY;

enum type
{
    EMPTY,
    CROSS,
    CIRCLE
};

type board[9] = {type::EMPTY, type::EMPTY, type::EMPTY,
                 type::EMPTY, type::EMPTY, type::EMPTY,
                 type::EMPTY, type::EMPTY, type::EMPTY};

void init()
{
    //load the screen
    lv_scr_load(objects.game_screen);
    Random random = Random();
    player = random % 2 == 0 ? type::CROSS : type::CIRCLE;
}

void game()
{
    init();
    lv_obj_add_event_cb(objects.start, start_clicked, LV_EVENT_CLICKED, NULL);
           
}