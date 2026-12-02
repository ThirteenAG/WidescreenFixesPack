      // The plugins pages are shown in the Game category's settings list, like the Controls category's keyboard page
      private var ffShown:Boolean = false;

      private var ffReturn:int = 0;

      private var ffCrumbs:Array = [];

      private var ffInfobar:* = null;

      private var ffTop:Number = NaN;

      private function ffCall(param1:String, param2:int = 0, param3:int = 0) : String
      {
         var _loc4_:* = ExternalInterface.call("FusionFixMenu",param1,param2,param3);
         return _loc4_ == null ? "" : String(_loc4_);
      }

      private function ffOpen() : Boolean
      {
         return this.ffShown && this.categoryOpened && this.entry_details_mc != null;
      }

      // The Plugins row at the end of the Game list (the list builds itself again after a reset)
      private function ffAddRow() : void
      {
         var _loc1_:* = this.entry_details_mc;
         if(this.ffShown || _loc1_ == null || !this.categoryOpened || _loc1_.activeSection != "gameplay" || _loc1_.subSection != "")
         {
            return;
         }
         var _loc2_:Vector.<ButtonData> = _loc1_.ButtonTypes;
         if(_loc2_ == null || _loc2_.length == 0 || _loc2_[_loc2_.length - 1].data.ffPlugins == true)
         {
            return;
         }
         if(isNaN(this.ffTop))
         {
            this.ffTop = _loc1_.menu_container_mc.y;
         }
         var _loc3_:String = this.ffCall("name");
         if(_loc3_ == "")
         {
            return;
         }
         var _loc4_:int = int(_loc1_.currentIndex);
         _loc2_.push(new ButtonData(100,_loc3_,{
            "type":"button",
            "buttonAction":this.ffEnter,
            "ffPlugins":true
         }));
         _loc1_.BuildMenu(_loc2_);
         _loc1_.Highlight(Math.min(_loc4_,_loc2_.length - 1));
      }

      // Rows from the fix: kind (o opens a page, v value, p value that accept applies, a action), enabled, label,
      // help, value, the value left of it, the one right of it
      private function ffRows() : Vector.<ButtonData>
      {
         var _loc1_:Vector.<ButtonData> = new Vector.<ButtonData>(0);
         var _loc2_:Array = this.ffCall("rows").split("\n");
         var _loc3_:int = 0;
         var _loc4_:Array = null;
         var _loc5_:Object = null;
         while(_loc3_ < _loc2_.length)
         {
            _loc4_ = String(_loc2_[_loc3_]).split("\t");
            if(_loc4_.length >= 7)
            {
               _loc5_ = {
                  "desc":_loc4_[3],
                  "ffKind":_loc4_[0],
                  "ffEnabled":_loc4_[1] == "1"
               };
               if(_loc4_[0] == "v" || _loc4_[0] == "p")
               {
                  _loc5_.type = "int";
                  _loc5_.settings = [_loc4_[5],_loc4_[4],_loc4_[6]];
                  _loc5_.initial = 1;
                  _loc5_.setter = this.ffChange;
               }
               else
               {
                  _loc5_.type = "button";
                  _loc5_.buttonAction = this.ffAccept;
               }
               _loc1_.push(new ButtonData(_loc1_.length,_loc4_[2],_loc5_));
            }
            _loc3_ = _loc3_ + 1;
         }
         return _loc1_;
      }

      // The list with the fix's rows; param2: keep the list's scroll position
      private function ffShow(param1:int, param2:Boolean) : void
      {
         var _loc3_:* = this.entry_details_mc;
         var _loc4_:Vector.<ButtonData> = this.ffRows();
         if(_loc4_.length == 0)
         {
            return;
         }
         var _loc5_:Number = _loc3_.menuScrollPosition;
         _loc3_.ButtonTypes = _loc4_;
         _loc3_.ResetFunction = null;
         _loc3_.SaveFunction = null;
         _loc3_.BuildMenu(_loc4_);
         var _loc6_:int = 0;
         while(_loc6_ < _loc4_.length)
         {
            if(!_loc4_[_loc6_].data.ffEnabled)
            {
               _loc3_.SetEnabledButtonState(_loc6_,false);
            }
            _loc6_ = _loc6_ + 1;
         }
         if(param2)
         {
            _loc3_.menuScrollPosition = _loc5_;
         }
         else
         {
            _loc3_.menu_container_mc.y = this.ffTop;
         }
         _loc3_.Highlight(Math.max(0,Math.min(param1,_loc4_.length - 1)));
      }

      // Values changed: the rows again in place (a full rebuild when rows were added or removed)
      private function ffRefresh() : void
      {
         var _loc1_:* = this.entry_details_mc;
         var _loc2_:Vector.<ButtonData> = this.ffRows();
         var _loc3_:Vector.<ButtonData> = _loc1_.ButtonTypes;
         var _loc4_:Boolean = _loc2_.length == _loc3_.length;
         var _loc5_:int = 0;
         while(_loc4_ && _loc5_ < _loc2_.length)
         {
            _loc4_ = _loc2_[_loc5_].str == _loc3_[_loc5_].str && _loc2_[_loc5_].data.ffKind == _loc3_[_loc5_].data.ffKind;
            _loc5_ = _loc5_ + 1;
         }
         if(!_loc4_)
         {
            this.ffShow(int(_loc1_.currentIndex),true);
            return;
         }
         _loc5_ = 0;
         while(_loc5_ < _loc2_.length)
         {
            _loc3_[_loc5_].data = _loc2_[_loc5_].data;
            _loc1_.Menu[_loc5_].buttonData = _loc3_[_loc5_];
            _loc1_.SetEnabledButtonState(_loc5_,_loc2_[_loc5_].data.ffEnabled);
            _loc5_ = _loc5_ + 1;
         }
         var _loc6_:Number = _loc1_.menuScrollPosition;
         _loc1_.Highlight(int(_loc1_.currentIndex));
         _loc1_.menuScrollPosition = _loc6_;
      }

      private function ffEnter() : *
      {
         var _loc1_:* = this.entry_details_mc;
         this.ffReturn = int(_loc1_.currentIndex);
         this.ffCrumbs = [this.ffCall("open")];
         this.ffShown = true;
         menu_parent.PlaySound(SoundIDs.SELECT);
         menu_parent.AddBreadCrumb(this.ffCrumbs[0]);
         this.ffShow(0,false);
      }

      private function ffChange(param1:*) : *
      {
         var _loc2_:* = this.entry_details_mc;
         var _loc3_:Object = _loc2_.ButtonTypes[_loc2_.currentIndex].data;
         if(_loc3_.ffEnabled)
         {
            this.ffCall("change",_loc2_.currentIndex,int(param1) == 0 ? -1 : 1);
         }
         this.ffRefresh();
      }

      private function ffAccept() : *
      {
         var _loc1_:* = this.entry_details_mc;
         var _loc2_:Object = _loc1_.ButtonTypes[_loc1_.currentIndex].data;
         if(!_loc2_.ffEnabled)
         {
            menu_parent.PlaySound(SoundIDs.ERROR);
            return;
         }
         var _loc3_:Array = this.ffCall("accept",_loc1_.currentIndex).split("\t");
         if(_loc3_[0] == "enter")
         {
            menu_parent.PlaySound(SoundIDs.SELECT);
            this.ffCrumbs.push(_loc3_[1]);
            menu_parent.AddBreadCrumb(_loc3_[1]);
            this.ffShow(0,false);
         }
         else if(_loc3_[0] == "reset")
         {
            this.ffReset();
         }
         else
         {
            menu_parent.PlaySound(SoundIDs.SELECT);
            this.ffRefresh();
         }
      }

      // The game's reset question, then the plugin's settings to their defaults
      private function ffReset() : void
      {
         var _loc1_:* = this.entry_details_mc;
         if(_loc1_.popup_open || this.ffCall("resettable") != "1")
         {
            return;
         }
         _loc1_.popup_open = true;
         menu_parent.OpenPopup(this,this.ffResetResponse,game.GlobalGui.DialogIndices.OPTIONS_RESET);
      }

      public function ffResetResponse(param1:String) : void
      {
         this.entry_details_mc["popup_open"] = false;
         if(param1 == "a")
         {
            this.ffCall("reset");
         }
         this.ffRefresh();
      }

      // Accept on a preset row applies it; the list handles the other rows
      private function ffSelect() : Boolean
      {
         var _loc1_:* = this.entry_details_mc;
         if(_loc1_.popup_open || _loc1_.ButtonTypes.length == 0)
         {
            return true;
         }
         var _loc2_:Object = _loc1_.ButtonTypes[_loc1_.currentIndex].data;
         if(_loc2_.ffKind != "p")
         {
            return false;
         }
         this.ffAccept();
         return true;
      }

      // Left/Right on a row that can't change now
      private function ffLocked() : Boolean
      {
         var _loc1_:* = this.entry_details_mc;
         if(_loc1_.popup_open)
         {
            return true;
         }
         var _loc2_:Object = _loc1_.ButtonTypes[_loc1_.currentIndex].data;
         if(_loc2_.ffKind == "v" || _loc2_.ffKind == "p")
         {
            if(!_loc2_.ffEnabled)
            {
               menu_parent.PlaySound(SoundIDs.ERROR);
               return true;
            }
         }
         return false;
      }

      // Back goes up one page inside the plugins; on the plugins list back to the Plugins row of the Game list
      private function ffBack() : Boolean
      {
         var _loc1_:* = this.entry_details_mc;
         if(_loc1_.popup_open || menu_parent.inMotion)
         {
            return true;
         }
         var _loc2_:Array = this.ffCall("back").split("\t");
         menu_parent.PlaySound(SoundIDs.BACK);
         if(_loc2_[0] == "up" && this.ffCrumbs.length > 1)
         {
            menu_parent.RemoveBreadCrumb(this.ffCrumbs.pop());
            this.ffShow(int(_loc2_[2]),false);
            return true;
         }
         this.ffClose();
         _loc1_.currentIndex = 0;
         _loc1_.menu_container_mc.y = this.ffTop;
         _loc1_.RefreshData();
         this.ffAddRow();
         _loc1_.Highlight(Math.min(this.ffReturn,_loc1_.ButtonTypes.length - 1));
         return true;
      }

      // Leaves the plugins pages (their breadcrumbs go)
      private function ffClose() : void
      {
         while(this.ffCrumbs.length > 0)
         {
            menu_parent.RemoveBreadCrumb(this.ffCrumbs.pop());
         }
         this.ffShown = false;
         this.ffInfobar = null;
         if(this.entry_details_mc != null)
         {
            this.entry_details_mc.values_mc.desc.wordWrap = false;
            this.entry_details_mc.values_mc.desc.multiline = false;
         }
      }

      // The list's key line with Back going up one page; Reset only for a plugin's page
      private function ffKeyLine() : void
      {
         var _loc1_:* = this.entry_details_mc;
         if(_loc1_.infobarItems == this.ffInfobar || _loc1_.ButtonTypes.length == 0)
         {
            return;
         }
         var _loc2_:Vector.<infobar_item> = new Vector.<infobar_item>();
         _loc2_.push(new infobar_item_new(game,Infobar.CTRL_B,"hide","$menu_back",new command(this,this.Back)));
         if(_loc1_.ButtonTypes[_loc1_.currentIndex].data.type == "button" && menu_parent.deviceType != 0)
         {
            _loc2_.push(new infobar_item_new(game,Infobar.CTRL_A,"hide","$menu_select",new command(this,this.Select)));
         }
         if(this.ffCall("resettable") == "1")
         {
            _loc2_.push(new infobar_item_new(game,Infobar.CTRL_X,"hide","$reset",new command(this,this.SelectX)));
         }
         _loc1_.infobarItems = _loc2_;
         this.ffInfobar = _loc2_;
         menu_parent.setupInfoBar(_loc2_);
      }

      // Page Up/Down (from the fix): a page of rows; Home/End: the first and the last row
      private function ffPage(param1:int) : void
      {
         var _loc2_:* = this.entry_details_mc;
         if(_loc2_.Menu.length == 0 || _loc2_.popup_open)
         {
            return;
         }
         var _loc3_:int = int(_loc2_.currentIndex);
         var _loc4_:int = Math.max(1,int(Math.floor(_loc2_.menu_mask_mc.height / 24)) - 1);
         if(param1 == -2)
         {
            _loc3_ = 0;
         }
         else if(param1 == 2)
         {
            _loc3_ = _loc2_.Menu.length - 1;
         }
         else
         {
            _loc3_ = _loc3_ + param1 * _loc4_;
         }
         _loc3_ = Math.max(0,Math.min(_loc2_.Menu.length - 1,_loc3_));
         if(_loc3_ != _loc2_.currentIndex)
         {
            menu_parent.PlaySound(_loc3_ < _loc2_.currentIndex ? SoundIDs.SCROLL_UP : SoundIDs.SCROLL_DOWN);
            _loc2_.Highlight(_loc3_);
         }
      }

      // Every frame: the Plugins row, the page keys, settings changed elsewhere (an editor, a preset)
      private function ffUpdate() : void
      {
         if(this.ffShown && (!this.categoryOpened || this.entry_details_mc == null || !this.entry_details_mc.visible))
         {
            this.ffClose();
         }
         if(!this.categoryOpened || this.entry_details_mc == null)
         {
            return;
         }
         this.ffAddRow();
         if(!this.ffShown)
         {
            return;
         }
         this.ffKeyLine();
         // Help texts are longer than the list's value captions: wrapped under the value
         var _loc2_:* = this.entry_details_mc.values_mc.desc;
         if(!_loc2_.wordWrap)
         {
            _loc2_.wordWrap = true;
            _loc2_.multiline = true;
            _loc2_.width = 560;
         }
         var _loc1_:String = this.ffCall("key");
         if(_loc1_ != "")
         {
            this.ffPage(int(_loc1_));
         }
         if(this.ffCall("changed") == "1" && !this.entry_details_mc["popup_open"])
         {
            this.ffRefresh();
         }
      }
